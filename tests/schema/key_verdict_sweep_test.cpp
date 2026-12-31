#include "schema/key_verdict_support.h"
#include "schema/artifact_replay_support.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"
#include "nucleus/config_node.h"
#include "nucleus/config_space.h"

#include "nucleus/argv/argv_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/converters.h"
#include "nucleus/schema/identity_group.h"
#include "nucleus/schema/constraint_group.h"

#include "nucleus/keyspace/key_path.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <stdexcept>

using namespace nucleus;
using namespace nucleus::key_verdict_test;

namespace {

const anchor cluster = anchor::keyspace("cluster");
const anchor server  = anchor::keyspace("cluster/server");

void declare(config_space_builder &builder, const std::vector<schema_element> &elements)
{
    for(const schema_element &each : elements)
        REQUIRE(builder.register_element(each));
}

void declare_cluster(config_space_builder &builder)
{
    declare(builder, {element("cluster", anchor::root()), element("mode", cluster), repeated_element("peer", cluster), element("name", anchor::keyspace("cluster/peer"))});
}

void declare_server(config_space_builder &builder, const schema_element &key = key_of_server())
{
    declare(builder, {element("server", cluster), key, element("alias", server), element("host", server), repeated_element("node", server), element("at", anchor::keyspace("cluster/server/node")), element("tls", server), element("cert", anchor::keyspace("cluster/server/tls"))});
}

config_space space_with(const constraint_group &group, const std::vector<schema_element> &more = {})
{
    config_space_builder builder;
    declare_cluster(builder);
    declare_server(builder);
    declare(builder, more);
    REQUIRE(builder.register_constraint_group(group));
    return builder_result_test::built(builder);
}

exclusion_group name_and_alias() { return exclusion_group("naming", server).members({"name", "alias"}); }

expected<void, std::string> refuses_a_named_alias(const config_node &container)
{
    if(container["name"].exists() && container["alias"].exists())
        return nucleus::unexpected(std::string("a named server has no alias"));
    return {};
}

expected<void, std::string> refuses_a_name_beside_a_mode(const config_node &container)
{
    if(container["server"]["name"].exists() && container["mode"].exists())
        return nucleus::unexpected(std::string("a mode leaves the server without a name"));
    return {};
}

// The words are the end of the refusal, so an exception without a text gives none.
template<typename Thrown>
void check_thrown_for_a_name(const Thrown &thrown, const std::string &words)
{
    const auto throws_for_a_name = [thrown](const config_node &container) -> expected<void, std::string>
    {
        if(container["name"].exists())
            throw Thrown(thrown);
        return {};
    };
    const values       unwritten{{"cluster/server/a/host", "h"}, {"cluster/server/a/node[0]/at", "1"}};
    const load_options select_a{.selection = "a"};
    const config_space space  = space_with(validate_group("naming", server, throws_for_a_name));
    const load_result  loaded = load_values(space, unwritten, select_a);
    CHECK(content_of(loaded) == content{{"cluster/server/host", "h"}, {"cluster/server/node[0]/at", "1"}});
    for(const artifact form : every_artifact)
    {
        const rendering text = rendered(form, *loaded, space);
        check_key_refused(text, "a", "the check of the content with this key threw an exception" + words);
        CHECK(text.error().message.ends_with(words));
    }
    CHECK(argv::render_document(*loaded, {}, key_path::parse("cluster/server/node").value()).value_or("refused") == "--0-at=1\n");
    values written = unwritten;
    written.emplace_back("cluster/server/a/name", "a");
    CHECK_THROWS_AS(load_values(space, written, select_a), Thrown);
}

}

TEST_CASE("a key that breaks the bound of a constraint group stands in no artifact", "[schema][group][replay][xml]")
{
    const std::string at_most = "constraint group 'naming' on 'cluster/server' requires at most 1 active member(s) but 2 are active: 'name', 'alias'";
    const std::string exactly = "constraint group 'naming' on 'cluster/server' requires exactly 1 active member(s) but 2 are active: 'name', 'alias'";
    check_verdicts("at most one", space_with(name_and_alias().at_most(1)), {{"a", {{"alias", "x"}}, "", "", at_most}, {"a", {{"host", "h"}}, "", "", ""}});
    // Only a written key gives a server that the bound accepts with it.
    check_verdicts("exactly one", space_with(name_and_alias().exactly(1)), {{"a", {{"alias", "x"}}, "", "", exactly}, {"a", {{"name", "a"}}, "", "", ""}});
    check_verdicts("at least one", space_with(name_and_alias().at_least(1)), {{"a", {{"alias", "x"}}, "", "", ""}, {"a", {{"name", "a"}}, "", "", ""}});
    check_verdicts("at most one with the name a", space_with(exclusion_group("naming", server).member("name", when_value("a")).member("alias").at_most(1)),
                   {{"a", {{"alias", "x"}}, "", "", at_most}, {"b", {{"alias", "x"}}, "", "", ""}});
}

TEST_CASE("a key that fills an option of a choice in part stands in no artifact", "[schema][group][replay][xml]")
{
    const constraint_group naming = choice("naming", server).option(all_of({"name", "alias"})).option(member("host")).exactly(1);
    check_verdicts("choice", space_with(naming),
                   {{"a", {{"host", "h"}}, "", "", "constraint group 'naming': bundle {name, alias} in 'cluster/server' is partially present (1 of 2)"},
                    {"a", {{"name", "a"}, {"alias", "x"}}, "", "", ""}});
}

TEST_CASE("a key that a host validator refuses stands in no artifact, and the error holds the words of the validator", "[schema][group][replay][xml]")
{
    check_verdicts("on the server", space_with(validate_group("naming", server, refuses_a_named_alias)),
                   {{"a", {{"alias", "x"}}, "", "", "constraint group 'naming' rejected 'cluster/server': a named server has no alias"},
                    {"a", {{"host", "h"}}, "", "", ""}});
    check_verdicts("above the server", space_with(validate_group("naming", cluster, refuses_a_name_beside_a_mode)),
                   {{"a", {{"host", "h"}}, "", "m", "constraint group 'naming' rejected 'cluster': a mode leaves the server without a name"},
                    {"a", {{"host", "h"}}, "", "", ""}});
}

TEST_CASE("a key that refers to no identifier stands in no artifact", "[schema][group][replay][xml]")
{
    config_space_builder builder;
    schema_element       key = key_of_server();
    key.keyref_into          = "peers";
    declare_cluster(builder);
    REQUIRE(builder.register_identity_group(identity_group("peers", cluster).members({"peer"}).field("name")));
    declare_server(builder, key);
    check_verdicts("keyref", builder_result_test::built(builder),
                   {{"a", {{"host", "h"}}, "b", "", "keyref 'cluster/server/name'='a' matches no identifier (0 targets) in namespace 'peers'"},
                    {"a", {{"host", "h"}}, "a", "", ""}});
}

// An identity group refuses a server that holds a value and no name, so only an empty element leaves the key of this one unwritten.
TEST_CASE("a key that repeats the identifier of another element stands in no artifact", "[schema][group][replay][xml]")
{
    config_space_builder builder;
    declare_cluster(builder);
    declare_server(builder);
    REQUIRE(builder.register_identity_group(identity_group("names", cluster).members({"server", "peer"}).field("name")));
    check_verdicts("identity group", builder_result_test::built(builder),
                   {{"a", {}, "a", "", "identity group 'names': identifier 'name'='a' is not unique within the slice"}, {"a", {}, "b", "", ""}});
}

// docs/constraint-groups.md, "Keys that no source wrote".
TEST_CASE("a host validator that throws for a key that no source wrote refuses the key and not the load", "[schema][group][replay][xml]")
{
    SECTION("an exception with a text")
    {
        check_thrown_for_a_name(std::runtime_error("no \x1b[31mnumber"), ": no \\x1b[31mnumber");
    }
    SECTION("an exception without a text")
    {
        check_thrown_for_a_name(7, "");
    }
}

// docs/constraint-groups.md, "Host-validator valve".
TEST_CASE("a host validator runs once more where no source wrote the key of the selected server", "[schema][group][replay]")
{
    std::size_t        calls = 0;
    const config_space space = space_with(validate_group("counted", server, [&calls](const config_node &) -> expected<void, std::string>
                                                         { ++calls; return {}; }),
                                          {typed_element<std::int32_t>("port", server)});
    REQUIRE(load_values(space, {{"cluster/server/a/name", "a"}, {"cluster/server/a/host", "h"}}));
    CHECK(calls == 1);
    REQUIRE(load_values(space, {{"cluster/server/a/host", "h"}}));
    CHECK(calls == 3);
    check_refused(load_values(space, {{"cluster/server/a/port", "x"}}), errc::failed_conversion, "cluster/server/port");
    CHECK(calls == 4);
}
