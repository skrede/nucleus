#include "argv/anchored_flag_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/format.h"
#include "nucleus/config_space.h"

#include "nucleus/argv/argv_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::anchored_flag_test;

namespace {

// cluster / node[] / {port, route[] / {id, v}}, the routes merged by `mode`
config_space routed_space(merge_mode mode)
{
    const anchor         node  = anchor::keyspace("cluster/node");
    const anchor         route = anchor::keyspace("cluster/node/route");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), repeated_element("node", anchor::keyspace("cluster")), element("port", node), merging(repeated_element("route", node), mode), element("id", route), element("v", route)})
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_identity_group(identity_group("routes", node).members({"route"}).field("id")));
    return builder_result_test::built(builder);
}

std::string refusal(const std::string &key, const std::string &container)
{
    return nucleus::format("malformed_source: source 'stack[1]': key path '{}' addresses repeated container '{}' without naming an instance", key, container);
}

}

// docs/cli-grammar.md, "Ordinal segment rule": a flag gives every repeated container that it crosses an ordinal.
TEST_CASE("an override that leaves out the ordinal of an inner container is refused", "[argv][anchor][ordinal]")
{
    const config_space space = cluster_space();
    const values       bare{{"cluster/node[0]/port", "1"}};
    const values       held{{"cluster/node[0]/port", "1"}, {"cluster/node[0]/way[0]/via", "a"}};
    for(const values &base : {bare, held})
    {
        CHECK(loaded(space, {}, base, from_root("cluster-node-0-way-via=x")) == refusal("cluster/node/0/way/via", "cluster/node/way"));
        CHECK(loaded(space, {}, base, from_root("cluster-node[0]-way-via=x")) == refusal("cluster/node[0]/way/via", "cluster/node/way"));
        for(const reader by : readers)
            CHECK(loaded(space, {}, base, flags_beneath(space, by, "cluster/node[0]", {"way-via=x"})) == refusal("cluster/node[0]/way/via", "cluster/node/way"));
    }
}

TEST_CASE("an override that leaves out the ordinal of an inner container is refused in every merge mode", "[argv][anchor][ordinal]")
{
    const config_space space = routed_space(GENERATE(merge_mode::replace_by_ordinal, merge_mode::replace_by_key, merge_mode::unite));
    const values       bare{{"cluster/node[0]/port", "1"}};
    const values       held{{"cluster/node[0]/port", "1"}, {"cluster/node[0]/route[0]/id", "r0"}};
    for(const values &base : {bare, held})
    {
        CHECK(loaded(space, {}, base, source_handle(argv_source({"--cluster-node-0-route-id=r1", "--cluster-node-0-route-v=9"}))) == refusal("cluster/node/0/route/id", "cluster/node/route"));
        for(const reader by : readers)
        {
            CHECK(loaded(space, {}, base, flags_beneath(space, by, "cluster/node[0]", {"route-id=r1", "route-v=9"})) == refusal("cluster/node[0]/route/id", "cluster/node/route"));
            CHECK(loaded(space, {}, base, flags_beneath(space, by, "cluster/node[0]/route", {"id=r1", "v=9"})) == refusal("cluster/node[0]/route/id", "cluster/node/route"));
        }
    }
}

TEST_CASE("an override that names the inner instance, or gives a whole list, still loads", "[argv][anchor][ordinal]")
{
    const config_space space = cluster_space();
    const values       base{{"cluster/node[0]/port", "1"}, {"cluster/node[0]/way[0]/via", "a"}};
    for(const reader by : readers)
    {
        CHECK(loaded(space, {}, base, flags_beneath(space, by, "cluster/node[0]", {"way-0-via=x"})) == "loaded cluster/node[0]/port=1 cluster/node[0]/way[0]/via=x");
        CHECK(loaded(space, {}, base, flags_beneath(space, by, "cluster/node[0]", {"way[3]-via=x"})) == "loaded cluster/node[0]/port=1 cluster/node[0]/way[0]/via=a cluster/node[0]/way[3]/via=x");
        CHECK(loaded(space, {}, base, flags_beneath(space, by, "cluster/node[0]", {"tag=x"})) == "loaded cluster/node[0]/port=1 cluster/node[0]/tag[0]=x cluster/node[0]/way[0]/via=a");
    }
}
