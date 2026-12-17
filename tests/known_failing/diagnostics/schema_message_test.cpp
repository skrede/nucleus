#include "known_failing/diagnostics/forged_message.h"

#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

config_space cluster_space()
{
    config_space_builder builder;
    for(const schema_element &declared : {element("cluster", anchor::root()),
                                          enum_element("mode", anchor::keyspace("cluster"), {"fast", "slow"}),
                                          repeated_element("node", anchor::keyspace("cluster")),
                                          element("name", anchor::keyspace("cluster/node"))})
        REQUIRE(builder.register_element(declared));
    REQUIRE(builder.register_identity_group(identity_group("nodes", anchor::keyspace("cluster")).members({"node"}).field("name")));
    REQUIRE(builder.register_element(keyref_element("target", anchor::keyspace("cluster"), "nodes")));
    return builder_result_test::built(builder);
}

std::string refusal(std::vector<std::pair<std::string, std::string>> values)
{
    const load_result result = load_values(cluster_space(), std::move(values));
    return result ? "" : result.error().message;
}

std::string enum_refusal(const std::string &mode)
{
    return refusal({{"cluster/mode", mode}});
}

std::string keyref_refusal(const std::string &target)
{
    return refusal({{"cluster/node[0]/name", "a"}, {"cluster/target", target}});
}

std::string duplicate_refusal(const std::string &name)
{
    return refusal({{"cluster/node[0]/name", name}, {"cluster/node[1]/name", name}});
}

}

TEST_CASE("an enum violation escapes the value it quotes", "[known_failing][diagnostics][!shouldfail]")
{
    REQUIRE(misquoted_parts(enum_refusal(forging_text), 1, forging_text) == "");
}

TEST_CASE("a keyref violation escapes the value it quotes", "[known_failing][diagnostics][!shouldfail]")
{
    REQUIRE(misquoted_parts(keyref_refusal(forging_text), 1, forging_text) == "");
}

TEST_CASE("a duplicate-identifier violation escapes the value it quotes", "[known_failing][diagnostics][!shouldfail]")
{
    REQUIRE(misquoted_parts(duplicate_refusal(forging_text), 1, forging_text) == "");
}

TEST_CASE("a schema violation quotes a printable value as it is", "[diagnostics]")
{
    for(const std::string &message : {enum_refusal(printable_text), keyref_refusal(printable_text), duplicate_refusal(printable_text)})
    {
        REQUIRE(misquoted_parts(message, 1, printable_text) == "");
        REQUIRE(message.find("'" + printable_text + "'") != std::string::npos);
    }
}
