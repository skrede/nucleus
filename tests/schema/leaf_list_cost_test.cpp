#include "schema/leaf_list_test_support.h"

#include "known_failing/strain/counted_allocation.h"

#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>

using namespace nucleus;
using namespace nucleus::leaf_list_test;

namespace {

// Doubling the lists doubles linear work and quadruples quadratic work.
constexpr double linear_growth_limit = 2.5;

constexpr std::array<std::size_t, 3> counts{250, 500, 1000};

struct load_shape
{
    values                   content;
    std::vector<std::string> flags;
    std::size_t              loaded;
};

// n instances of `container`, each with a list of one element. A list with an ordinal has a gap to close.
load_shape one_list_each(std::size_t count, const std::string &container, const std::string &list)
{
    load_shape shape{{}, {}, count};
    for(std::size_t i = 0; i != count; ++i)
        shape.content.emplace_back(container + "[" + std::to_string(i) + "]/" + list, "v");
    return shape;
}

// Every other ordinal is left out.
load_shape one_long_list(std::size_t count)
{
    load_shape shape{{}, {}, count};
    for(std::size_t i = 0; i != count; ++i)
        shape.content.emplace_back("tag[" + std::to_string(2 * i) + "]", "v");
    return shape;
}

load_shape inherited_lists(std::size_t count)
{
    load_shape shape = one_list_each(count, "server", "tag[7]");
    shape.content.emplace_back("server/node[0]/tag[3]", "v");
    shape.loaded = 2 * count;
    return shape;
}

load_shape overridden_lists(std::size_t count)
{
    load_shape shape = one_list_each(count, "node", "tag[7]");
    for(std::size_t i = 0; i != count; ++i)
        shape.flags.push_back("--cluster-node-" + std::to_string(i) + "-tag[5]=w");
    shape.loaded = 2 * count;
    return shape;
}

// n lists that a flag with every ordinal in brackets gives whole.
load_shape replaced_lists(std::size_t count)
{
    load_shape shape = one_list_each(count, "node", "tag[7]");
    for(std::size_t i = 0; i != count; ++i)
        shape.flags.push_back("--cluster-node[" + std::to_string(i) + "]-tag[0]=w");
    return shape;
}

// The flags behind a plain ordinal leave a gap in every list, which the bracketed ones alone would give whole.
load_shape undecided_lists(std::size_t count)
{
    load_shape shape = replaced_lists(count);
    for(std::size_t i = 0; i != count; ++i)
        shape.flags.push_back("--cluster-node-" + std::to_string(i) + "-tag[3]=x");
    shape.loaded = 3 * count;
    return shape;
}

// n lists that a flag behind a plain ordinal gives whole.
load_shape plainly_replaced_lists(std::size_t count)
{
    load_shape shape = one_list_each(count, "node", "tag[7]");
    for(std::size_t i = 0; i != count; ++i)
        shape.flags.push_back("--cluster-node-" + std::to_string(i) + "-tag[0]=w");
    return shape;
}

// One layer gives each of n lists through the instance and without naming it, and a flag gives each whole.
load_shape excused_lists(std::size_t count)
{
    load_shape shape = one_list_each(count, "server/a/node", "tag[0]");
    for(std::size_t i = 0; i != count; ++i)
    {
        shape.content.emplace_back("server/node[" + std::to_string(i) + "]/tag[1]", "v");
        shape.flags.push_back("--cluster-server-node-" + std::to_string(i) + "-tag[0]=w");
    }
    return shape;
}

// A list that the flags give n servers, one element of it behind a plain ordinal.
load_shape shared_list(std::size_t count)
{
    load_shape shape{{}, {"--cluster-server-node-0-tag[0]=w", "--cluster-server-node[0]-tag[1]=w"}, 3 * count};
    for(std::size_t i = 0; i != count; ++i)
        shape.content.emplace_back("server[" + std::to_string(i) + "]/node[0]/port", "1");
    return shape;
}

load_shape plain_flags_for_one_list(std::size_t count)
{
    return {{{"node[0]/tag", "v"}}, std::vector<std::string>(count, "--cluster-node-0-tag=w"), count};
}

// One list that n plain flags give, a bracket spelling its instance in every other one.
load_shape doubly_spelled_list(std::size_t count)
{
    load_shape shape = one_list_each(1, "node", "tag");
    for(std::size_t i = 0; i != count; ++i)
        shape.flags.emplace_back(i % 2 == 0 ? "--cluster-node-0-tag=w" : "--cluster-node[0]-tag=w");
    shape.loaded = count;
    return shape;
}

// The list that n plain flags give two servers.
load_shape shared_appended_list(std::size_t count)
{
    return {{{"server[0]/node[0]/port", "1"}, {"server[1]/node[0]/port", "1"}}, std::vector<std::string>(count, "--cluster-server-node-0-tag=w"), 2 * count + 2};
}

std::uint64_t allocations_to_load(load_shape shape)
{
    const config_space  space = list_space();
    source_stack        stack{runtime_layer(std::move(shape.content)), argv_layer(std::move(shape.flags))};
    const std::uint64_t before = known_failing::allocation_calls();
    const load_result   result = load_config(space, stack);
    const std::uint64_t calls  = known_failing::allocation_calls() - before;
    INFO((result ? std::string{} : result.error().message));
    REQUIRE(result);
    CHECK(result->keys().size() == shape.loaded);
    return calls;
}

template<typename Shape>
void check_linear(Shape shape)
{
    std::array<std::uint64_t, counts.size()> allocations{};
    for(std::size_t i = 0; i != counts.size(); ++i)
        allocations[i] = allocations_to_load(shape(counts[i]));
    CAPTURE(allocations);
    for(std::size_t i = 1; i != counts.size(); ++i)
        CHECK(static_cast<double>(allocations[i]) / static_cast<double>(allocations[i - 1]) < linear_growth_limit);
}

}

TEST_CASE("closing up n lists costs linear work", "[schema][leaf_list][cost]")
{
    for(const std::string container : {"node", "server/a/node", "server[0]/node"})
        check_linear([&container](std::size_t count)
                     { return one_list_each(count, container, "tag[7]"); });
    check_linear(one_long_list);
    check_linear(inherited_lists);
    check_linear(overridden_lists);
}

TEST_CASE("replacing n lists by ordinals that run from zero costs linear work", "[schema][leaf_list][cost]")
{
    check_linear(replaced_lists);
    check_linear(undecided_lists);
    check_linear(plainly_replaced_lists);
    check_linear(shared_list);
    check_linear(excused_lists);
}

TEST_CASE("n plain flags for one list cost linear work", "[schema][leaf_list][cost]")
{
    check_linear(plain_flags_for_one_list);
    check_linear(doubly_spelled_list);
    check_linear(shared_appended_list);
}

TEST_CASE("loading n lists of plain entries costs linear work", "[schema][leaf_list][cost]")
{
    for(const std::string container : {"node", "server/a/node", "server[0]/node"})
        check_linear([&container](std::size_t count)
                     { return one_list_each(count, container, "tag"); });
}
