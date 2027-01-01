#include "diagnostics/message_row.h"

#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/expected.h"
#include "nucleus/config_node.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"
#include "nucleus/schema/constraint_group.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;
using namespace nucleus::message_test;

namespace {

std::string refusal(const config_space &space, std::vector<std::pair<std::string, std::string>> values)
{
    const load_result result = load_values(space, std::move(values));
    return result ? "" : result.error().message;
}

std::string enum_refusal(const std::string &text)
{
    return refusal(sealed_space({enum_element("mode", anchor::root(), {"fast", "slow"})}), {{"mode", text}});
}

std::string unique_refusal(const std::string &text)
{
    const config_space space = sealed_space({repeated_element("node", anchor::root()), unique_element("host", anchor::keyspace("node"))});
    return refusal(space, {{"node[0]/host", text}, {"node[1]/host", text}});
}

config_space node_space(const std::string &group)
{
    config_space_builder builder;
    for(const schema_element &declared : {repeated_element("node", anchor::root()), element("name", anchor::keyspace("node")), element("host", anchor::keyspace("node"))})
        REQUIRE(builder.register_element(declared));
    REQUIRE(builder.register_identity_group(identity_group(group, anchor::root()).members({"node"}).field("name")));
    REQUIRE(builder.register_element(keyref_element("target", anchor::root(), group)));
    return builder_result_test::built(builder);
}

std::string unmatched_keyref_refusal(const std::string &text)
{
    return refusal(node_space("nodes"), {{"node[0]/name", "a"}, {"target", text}});
}

std::string keyref_suggestion_refusal(const std::string &text)
{
    return refusal(node_space("nodes"), {{"node[0]/name", text}, {"target", "a"}});
}

std::string ambiguous_keyref_refusal(const std::string &text)
{
    return refusal(node_space("nodes"), {{"node[0]/name", text}, {"node[1]/name", text}, {"target", text}});
}

std::string duplicate_identifier_refusal(const std::string &text)
{
    return refusal(node_space("nodes"), {{"node[0]/name", text}, {"node[1]/name", text}});
}

std::string unidentified_member_refusal(const std::string &text)
{
    return refusal(node_space(text), {{"node[0]/host", "a"}});
}

std::string group_refusal(const constraint_group &group, std::vector<std::pair<std::string, std::string>> values)
{
    config_space_builder builder;
    for(const char *const name : {"cert", "key", "token"})
        REQUIRE(builder.register_element(element(name, anchor::root())));
    REQUIRE(builder.register_constraint_group(group));
    return refusal(builder_result_test::built(builder), std::move(values));
}

std::string verdict_refusal(const std::string &text)
{
    const auto refuse = [text](const config_node &) -> expected<void, std::string>
    { return nucleus::unexpected(text); };
    return group_refusal(validate_group("policy", anchor::root(), refuse), {{"key", "a"}});
}

std::string bundle_refusal(const std::string &text)
{
    return group_refusal(exclusion_group(text, anchor::root()).member(all_of({"cert", "key"})).at_most(1), {{"key", "a"}});
}

std::string bound_refusal(const std::string &text)
{
    return group_refusal(exclusion_group(text, anchor::root()).members({"key", "token"}).at_most(1), {{"key", "a"}, {"token", "b"}});
}

config_space keyed_space()
{
    return sealed_space({element("server", anchor::root()), primary_key_element("name", anchor::keyspace("server")), element("tls", anchor::keyspace("server")),
                         element("cert", anchor::keyspace("server/tls"))});
}

std::string undeclared_path_refusal(const std::string &text)
{
    return refusal(keyed_space(), {{"server/" + text + "/port", "a"}});
}

std::string container_value_refusal(const std::string &text)
{
    return refusal(keyed_space(), {{"server/" + text + "/tls", "a"}});
}

}

TEST_CASE("the check of values shows what it quotes", "[diagnostics]")
{
    check_rows({{"schema gate: a value outside the allowed values", enum_refusal, 1, reaching::any_text},
                {"schema gate: a unique value held twice", unique_refusal, 1, reaching::any_text}});
}

TEST_CASE("the check of key references shows what it quotes", "[diagnostics]")
{
    check_rows({{"schema gate: a key reference without a target", unmatched_keyref_refusal, 1, reaching::any_text},
                {"schema gate: an identifier suggested for a key reference", keyref_suggestion_refusal, 1, reaching::any_text},
                {"schema gate: a key reference with several targets", ambiguous_keyref_refusal, 2, reaching::any_text}});
}

TEST_CASE("the check of identity groups shows what it quotes", "[diagnostics]")
{
    check_rows({{"schema gate: an identifier held twice", duplicate_identifier_refusal, 1, reaching::any_text},
                {"schema gate: a member without its identifier", unidentified_member_refusal, 1, reaching::any_text}});
}

TEST_CASE("the check of constraint groups shows what it quotes", "[diagnostics]")
{
    check_rows({{"schema gate: the verdict of a host validator", verdict_refusal, 1, reaching::any_text},
                {"schema gate: a bundle given in part", bundle_refusal, 1, reaching::any_text},
                {"schema gate: a bound that is not met", bound_refusal, 1, reaching::any_text}});
}

TEST_CASE("the check of paths shows what it quotes", "[diagnostics]")
{
    check_rows({{"schema gate: an undeclared path", undeclared_path_refusal, 1, reaching::any_text},
                {"schema gate: a value on a container", container_value_refusal, 1, reaching::any_text}});
}

TEST_CASE("a verdict of several lines is one reason", "[diagnostics]")
{
    CHECK(verdict_refusal("first\nsecond\n  - third").ends_with("rejected '': first\\nsecond\\n  - third"));
}

TEST_CASE("names and allowed values of the schema are shown as they are", "[diagnostics]")
{
    const std::string  name  = "caf\xc3\xa9";
    const config_space modes = sealed_space({enum_element("mode", anchor::root(), {printable_text})});
    CHECK(refusal(modes, {{"mode", "caf"}}).ends_with("(did you mean '" + printable_text + "'?)"));
    CHECK(refusal(sealed_space({element(name, anchor::root())}), {{"cafe", "a"}}).ends_with("(did you mean '" + name + "'?)"));
    CHECK(refusal(sealed_space({required_element(name, anchor::root())}), {}).ends_with("required field '" + name + "' is missing"));
}
