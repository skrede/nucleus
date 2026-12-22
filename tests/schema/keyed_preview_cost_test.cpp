#include "known_failing/load_test_support.h"

#include "known_failing/strain/counted_allocation.h"

#include "support/builder_result_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using values = std::vector<std::pair<std::string, std::string>>;

// Doubling the content doubles linear work and quadruples quadratic work.
constexpr double linear_growth_limit = 2.5;

constexpr std::array<std::size_t, 3> counts{250, 500, 1000};

// cluster / server (keyed by name) / {user (unique), route[] merged by id / {port}, link[] merged by id / {port}}
config_space server_space(merge_mode mode)
{
    const anchor         server = anchor::keyspace("cluster/server");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server), unique_element("user", server),
                                      merging(repeated_element("route", server), mode), merging(repeated_element("link", server), mode)})
        REQUIRE(builder.register_element(each));
    for(const std::string collection : {"route", "link"})
    {
        for(const std::string field : {"id", "port"})
            REQUIRE(builder.register_element(element(field, anchor::keyspace("cluster/server/" + collection))));
        REQUIRE(builder.register_identity_group(identity_group(collection + "s", server).members({collection}).field("id")));
    }
    return builder_result_test::built(builder);
}

void add(values &content, const std::string &element, const std::string &id, const std::string &port)
{
    content.emplace_back("cluster/server/" + element + "/id", id);
    content.emplace_back("cluster/server/" + element + "/port", port);
}

// Every server holds one route, which its user refers to, beside `links` elements that name no server.
std::uint64_t allocations_to_load(std::size_t servers, std::size_t links)
{
    values content;
    for(std::size_t i = 0; i != servers; ++i)
    {
        const std::string server = "s" + std::to_string(i);
        content.emplace_back("cluster/server/" + server + "/user", "${rel:route[0]/port}");
        add(content, server + "/route[0]", "x", std::to_string(i));
    }
    for(std::size_t i = 0; i != links; ++i)
        add(content, "link[" + std::to_string(i) + "]", std::to_string(i), "1");
    const config_space  space  = server_space(merge_mode::unite);
    const std::uint64_t before = allocation_calls();
    const load_result   loaded = load_values(space, std::move(content), {.selection = "s0"});
    const std::uint64_t spent  = allocation_calls() - before;
    INFO(outcome_with_reason(loaded).substr(0, 200));
    REQUIRE(loaded);
    CHECK(loaded->get("cluster/server/user") == "0");
    return spent;
}

void check_linear(const std::vector<std::uint64_t> &spent)
{
    CAPTURE(spent);
    for(std::size_t i = 1; i < spent.size(); ++i)
        CHECK(static_cast<double>(spent[i]) / static_cast<double>(spent[i - 1]) < linear_growth_limit);
}

std::string compared(merge_mode mode, values content)
{
    for(auto &[path, text] : content)
        path.insert(0, "cluster/server/");
    return outcome_with_reason(load_values(server_space(mode), std::move(content), {.selection = "a"}));
}

}

TEST_CASE("comparing references into the keyed collections of n instances costs linear work", "[schema][unique][keyed][cost]")
{
    std::vector<std::uint64_t> alone;
    std::vector<std::uint64_t> beside;
    for(const std::size_t count : counts)
    {
        alone.push_back(allocations_to_load(count, 0));
        beside.push_back(allocations_to_load(count, count));
    }
    check_linear(alone);
    check_linear(beside);
}

// A reference is compared as it would load (docs/constraint-groups.md), and an instance loads what it merges with.
TEST_CASE("a unique reference into a keyed collection is compared as the merged collection answers it", "[schema][unique][keyed]")
{
    const std::string refused = "layering_violation: unique field 'user' in container 'cluster/server' has duplicate value '1' across instances: 'a', 'b'";
    const values      users{{"a/user", "${rel:route[1]/port}"}, {"b/user", "${rel:route[1]/port}"}};
    const auto        with = [&users](values content)
    {
        content.insert(content.end(), users.begin(), users.end());
        return content;
    };
    for(const merge_mode mode : {merge_mode::unite, merge_mode::replace_by_key})
    {
        CHECK(compared(mode, with({{"a/route[0]/id", "x"}, {"a/route[1]/id", "y"}, {"a/route[1]/port", "1"}, {"b/route[4]/id", "x"}, {"b/route[7]/id", "y"}, {"b/route[7]/port", "1"}})) == refused);
        CHECK(compared(mode, with({{"a/route[0]/id", "x"}, {"b/route[0]/id", "z"}, {"route[1]/id", "y"}, {"route[1]/port", "1"}})) == refused);
        CHECK(compared(mode, with({{"route[0]/id", "x"}, {"route[3]/id", "y"}, {"route[3]/port", "1"}})) == refused);
    }
}
