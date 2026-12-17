#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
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

std::vector<std::string> verdicts_in_order(const std::vector<schema_element> &elements)
{
    config_space_builder builder;
    REQUIRE(builder.register_element(element("cluster", anchor::root())));
    REQUIRE(builder.register_schema("cluster/node"));
    std::vector<std::string> verdicts;
    for(const schema_element &added : elements)
        verdicts.push_back(added.name + (builder.register_element(added) ? " accepted" : " refused"));
    return verdicts;
}

schema_element node_key()
{
    return identity_element("name", anchor::keyspace("cluster/node"));
}

schema_element repeated_node()
{
    return repeated_element("node", anchor::keyspace("cluster"));
}

// The outcomes of a load that refers to a known name and of one that refers to an unknown name.
std::vector<std::string> keyref_outcomes(const anchor &at, const std::string &prefix)
{
    config_space_builder builder;
    REQUIRE(builder.register_element(element("cluster", anchor::root())));
    REQUIRE(builder.register_element(merging(repeated_element("output", at), merge_mode::unite)));
    REQUIRE(builder.register_element(element("name", anchor::keyspace(prefix + "output"))));
    if(const registration_result group = builder.register_identity_group(identity_group("names", at).members({"output"}).field("name")); !group)
        return {group.error().message};
    REQUIRE(builder.register_element(keyref_element("target", at, "names")));
    const config_space       space = builder_result_test::built(builder);
    std::vector<std::string> outcomes;
    for(const std::string target : {"b", "z"})
    {
        runtime_source lower({{prefix + "output[0]/name", "a"}, {prefix + "target", target}});
        runtime_source upper({{prefix + "output[0]/name", "b"}});
        outcomes.push_back(outcome(load_config(space, source_stack{std::move(lower), std::move(upper)})));
    }
    return outcomes;
}

}

TEST_CASE("a primary key beneath a repeated ancestor is refused when the ancestor is registered last", "[schema]")
{
    REQUIRE(verdicts_in_order({node_key(), repeated_node()}) == std::vector<std::string>{"name accepted", "node refused"});

    config_space_builder builder;
    REQUIRE(builder.register_schema("cluster/node"));
    REQUIRE(builder.register_element(node_key()));
    const registration_result refused = builder.register_element(repeated_node());
    REQUIRE_FALSE(refused);
    CHECK(refused.error().code == errc::rejected_registration);
    CHECK(refused.error().message.find("'node'") != std::string::npos);
    CHECK(refused.error().message.find("'cluster/node/name'") != std::string::npos);
}

TEST_CASE("a primary key beneath a repeated ancestor is refused when the key is registered last", "[schema]")
{
    REQUIRE(verdicts_in_order({repeated_node(), node_key()}) == std::vector<std::string>{"node accepted", "name refused"});
}

TEST_CASE("an identity group can be anchored at the root", "[schema]")
{
    REQUIRE(keyref_outcomes(anchor::root(), "") == std::vector<std::string>{"loaded output[0]/name=a output[1]/name=b target=b", "schema_violation"});
}

TEST_CASE("an identity group can be anchored at a container", "[schema]")
{
    REQUIRE(keyref_outcomes(anchor::keyspace("cluster"), "cluster/") ==
            std::vector<std::string>{"loaded cluster/output[0]/name=a cluster/output[1]/name=b cluster/target=b", "schema_violation"});
}
