#include "known_failing/load_test_support.h"

#include "known_failing/strain/counted_allocation.h"

#include "support/builder_result_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/argv/argv_source.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>

using namespace nucleus;

namespace {

using values = std::vector<std::pair<std::string, std::string>>;

// Doubling the instances doubles linear work and quadruples quadratic work.
constexpr double linear_growth_limit = 2.5;

constexpr std::array<std::size_t, 3> counts{250, 500, 1000};

struct load_shape
{
    values                   content;
    std::vector<std::string> flags;
    std::size_t              loaded;
};

// cluster / server (keyed by name) / {host, port, node[] / port, route[] merged by id / port}
config_space server_space()
{
    const anchor         server = anchor::keyspace("cluster/server");
    const anchor         route  = anchor::keyspace("cluster/server/route");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server), element("host", server),
                                      element("port", server), repeated_element("node", server), element("port", anchor::keyspace("cluster/server/node")),
                                      merging(repeated_element("route", server), merge_mode::replace_by_key), element("id", route), element("port", route)})
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_identity_group(identity_group("routes", server).members({"route"}).field("id")));
    return builder_result_test::built(builder);
}

std::string at(const std::string &container, std::size_t ordinal) { return container + "[" + std::to_string(ordinal) + "]"; }

load_shape sharing_one_field(std::size_t count)
{
    load_shape shape{{{"cluster/server/host", "h"}}, {}, 2 * count};
    for(std::size_t i = 0; i != count; ++i)
        shape.content.emplace_back(at("cluster/server", i) + "/port", "1");
    return shape;
}

load_shape sharing_ten_nodes(std::size_t count)
{
    load_shape shape{{}, {}, 11 * count};
    for(std::size_t i = 0; i != 10; ++i)
        shape.content.emplace_back(at("cluster/server/node", i) + "/port", "1");
    for(std::size_t i = 0; i != count; ++i)
        shape.content.emplace_back(at("cluster/server", i) + at("/node", 10 + i) + "/port", "2");
    return shape;
}

load_shape sharing_routes(std::size_t count)
{
    load_shape shape{{{"cluster/server/route[0]/id", "x"}, {"cluster/server/route[0]/port", "1"}}, {}, 3 * count};
    for(std::size_t i = 0; i != count; ++i)
        shape.content.emplace_back(at("cluster/server", i) + "/route[0]/id", "y");
    return shape;
}

// Each flag finds its slot in one server alone.
load_shape overridden_nodes(std::size_t count)
{
    load_shape shape{{{"cluster/server/host", "h"}}, {}, 2 * count};
    for(std::size_t i = 0; i != count; ++i)
    {
        shape.content.emplace_back(at("cluster/server", i) + at("/node", i) + "/port", "2");
        shape.flags.push_back("--cluster-server-node-" + std::to_string(i) + "-port=5");
    }
    return shape;
}

std::uint64_t allocations_to_load(load_shape shape)
{
    const config_space  space = server_space();
    source_stack        stack{runtime_source(std::move(shape.content)), argv_source(std::move(shape.flags))};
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

// n instances that inherit a template of t values load n * t of them, so the work is linear in n for a fixed template.
TEST_CASE("inheriting content that names no instance costs linear work", "[schema][ordinal][cost]")
{
    check_linear(sharing_one_field);
    check_linear(sharing_ten_nodes);
    check_linear(sharing_routes);
}

TEST_CASE("overriding a slot of every instance without naming one costs linear work", "[schema][ordinal][cost]")
{
    check_linear(overridden_nodes);
}
