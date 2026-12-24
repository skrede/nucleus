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
using namespace nucleus::known_failing;

namespace {

using values = std::vector<std::pair<std::string, std::string>>;

// Doubling the content doubles linear work and quadruples quadratic work.
constexpr double linear_growth_limit = 2.5;

constexpr std::array<std::size_t, 3> counts{250, 500, 1000};
constexpr std::array<std::size_t, 4> shared_counts{50, 100, 200, 400};

// cluster / {tag[], peer[] merged by id / {port}, node[] / tag[],
//            server (keyed by name) / {user (unique), tag[], route[] merged by id / {port}, link[] merged by id / {port}}}
config_space server_space(merge_mode mode)
{
    const anchor         cluster = anchor::keyspace("cluster");
    const anchor         server  = anchor::keyspace("cluster/server");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), repeated_element("tag", cluster), merging(repeated_element("peer", cluster), mode), repeated_element("node", cluster),
                                      repeated_element("tag", anchor::keyspace("cluster/node")), element("server", cluster), primary_key_element("name", server), unique_element("user", server),
                                      repeated_element("tag", server), merging(repeated_element("route", server), mode), merging(repeated_element("link", server), mode)})
        REQUIRE(builder.register_element(each));
    for(const auto &[holder, collection] : values{{"cluster", "peer"}, {"cluster/server", "route"}, {"cluster/server", "link"}})
    {
        for(const std::string field : {"id", "port"})
            REQUIRE(builder.register_element(element(field, anchor::keyspace(holder + "/" + collection))));
        REQUIRE(builder.register_identity_group(identity_group(collection + "s", anchor::keyspace(holder)).members({collection}).field("id")));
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

// n elements that name no server, and n servers of which each refers to one of them. `flags` override what the first refers to.
std::uint64_t allocations_to_share(std::size_t count, const std::string &collection, const std::string &field, const std::vector<std::string> &flags)
{
    values content;
    for(std::size_t i = 0; i != count; ++i)
    {
        const std::string element = collection + "[" + std::to_string(i) + "]";
        content.emplace_back("cluster/server/s" + std::to_string(i) + "/user", "${abs:" + element + field + "}");
        content.emplace_back(element + field, "v" + std::to_string(i));
        if(!field.empty())
            content.emplace_back(element + "/id", std::to_string(i));
    }
    const config_space  space = server_space(merge_mode::unite);
    source_stack        stack{runtime_source(std::move(content)), argv_source(flags)};
    const std::uint64_t before = allocation_calls();
    const load_result   loaded = load_config(space, stack, {.selection = "s0"});
    const std::uint64_t spent  = allocation_calls() - before;
    INFO(outcome_with_reason(loaded).substr(0, 200));
    REQUIRE(loaded);
    CHECK(loaded->get("cluster/server/user") == (flags.empty() ? "v0" : "w"));
    return spent;
}

void check_shared(const std::string &collection, const std::string &field, const std::vector<std::string> &flags = {})
{
    CAPTURE(collection, flags);
    std::vector<std::uint64_t> spent;
    for(const std::size_t count : shared_counts)
        spent.push_back(allocations_to_share(count, collection, field, flags));
    check_linear(spent);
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

TEST_CASE("comparing n references into one keyed collection that names no instance costs linear work", "[schema][unique][keyed][cost]")
{
    check_shared("cluster/peer", "/port");
    check_shared("cluster/server/route", "/port");
}

TEST_CASE("comparing n references into one leaf list written with ordinals costs linear work", "[schema][unique][leaf_list][cost]")
{
    for(const std::string list : {"cluster/tag", "cluster/server/tag", "cluster/node[0]/tag"})
        check_shared(list, {});
}

TEST_CASE("an override in what n references read leaves the cost of comparing them linear", "[schema][unique][argv][cost]")
{
    check_shared("cluster/peer", "/port", {"--cluster-peer-0-port=w"});
    check_shared("cluster/server/route", "/port", {"--cluster-server-route-0-port=w"});
    // The second flag leaves an ordinal out, so the rest of the list stays to be read.
    check_shared("cluster/node[0]/tag", {}, {"--cluster-node-0-tag[0]=w", "--cluster-node-0-tag[2]=v2"});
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
