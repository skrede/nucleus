#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

config_space nested_space(merge_mode mode)
{
    config_space_builder builder;
    REQUIRE(builder.register_element(element("cluster", anchor::root())));
    REQUIRE(builder.register_element(repeated_element("node", anchor::keyspace("cluster"))));
    REQUIRE(builder.register_element(element("label", anchor::keyspace("cluster/node"))));
    REQUIRE(builder.register_element(merging(repeated_element("output", anchor::keyspace("cluster/node")), mode)));
    REQUIRE(builder.register_element(element("name", anchor::keyspace("cluster/node/output"))));
    REQUIRE(builder.register_element(element("path", anchor::keyspace("cluster/node/output"))));
    REQUIRE(builder.register_identity_group(identity_group("names", anchor::keyspace("cluster/node")).members({"output"}).field("name")));
    return builder_result_test::built(builder);
}

std::string replaced_by_label(const std::string &node, merge_mode mode)
{
    runtime_source lower({{"cluster/node[0]/label", "base"}, {"cluster/node[0]/output[0]/name", "a"}, {"cluster/node[0]/output[0]/path", "/a"}});
    runtime_source upper({{node + "/label", "new"}});
    return outcome(load_config(nested_space(mode), source_stack{std::move(lower), std::move(upper)}));
}

}

// A plain field makes the enclosing instance the replaced unit (docs/api-using.md, "Repeated elements").
TEST_CASE("replacing an instance replaces the keyed collections nested in it", "[known_failing][keyed][!shouldfail]")
{
    const std::vector<std::string> outcomes{replaced_by_label("cluster/node[0]", merge_mode::unite),
                                            replaced_by_label("cluster/node[0]", merge_mode::replace_by_key)};
    const std::string              replaced = "loaded cluster/node[0]/label=new";
    REQUIRE(outcomes == std::vector<std::string>{replaced, replaced});
}

TEST_CASE("replacing an instance replaces the ordinal collections nested in it", "[keyed]")
{
    REQUIRE(replaced_by_label("cluster/node[0]", merge_mode::replace_by_ordinal) == "loaded cluster/node[0]/label=new");
}

TEST_CASE("an instance that no upper layer addresses keeps the keyed collections nested in it", "[keyed]")
{
    const std::string kept = "loaded cluster/node[0]/label=base cluster/node[0]/output[0]/name=a cluster/node[0]/output[0]/path=/a cluster/node[1]/label=new";
    for(const merge_mode mode : {merge_mode::unite, merge_mode::replace_by_key})
        REQUIRE(replaced_by_label("cluster/node[1]", mode) == kept);
}
