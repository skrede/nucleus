#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_node.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/constraint_group.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

enum class shape : std::uint8_t
{
    plain,
    repeated,
    keyed
};

// server / host, auth / {token, cert}
config_space space_with(shape server, const constraint_group &group)
{
    config_space_builder builder;
    REQUIRE(builder.register_element(element("region", anchor::root())));
    REQUIRE(builder.register_element(server == shape::repeated ? repeated_element("server", anchor::root()) : element("server", anchor::root())));
    if(server == shape::keyed)
        REQUIRE(builder.register_element(primary_key_element("name", anchor::keyspace("server"))));
    for(const std::string name : {"host", "auth"})
        REQUIRE(builder.register_element(element(name, anchor::keyspace("server"))));
    for(const std::string name : {"token", "cert"})
        REQUIRE(builder.register_element(element(name, anchor::keyspace("server/auth"))));
    REQUIRE(builder.register_constraint_group(group));
    return builder_result_test::built(builder);
}

exclusion_group credentials()
{
    return exclusion_group("credentials", anchor::keyspace("server/auth")).members({"token", "cert"});
}

void check_refused(const load_result &result, const std::vector<std::string> &instances)
{
    INFO(outcome(result));
    REQUIRE_FALSE(result);
    CHECK(result.error().code == errc::schema_violation);
    std::string expected = "schema validation failed:";
    for(const std::string &instance : instances)
        expected += "\n  - constraint group 'credentials' on '" + instance + "' requires exactly 1 active member(s) but 0 are active: none";
    CHECK(result.error().message == expected);
}

void check_indexed(const load_result &result, const std::vector<std::string> &paths, const std::string &container)
{
    INFO(outcome(result));
    REQUIRE_FALSE(result);
    CHECK(result.error().code == errc::schema_violation);
    std::string expected = "schema validation failed:";
    for(const std::string &path : paths)
        expected += "\n  - path '" + path + "' indexes '" + container + "', which the schema does not declare repeated";
    CHECK(result.error().message == expected);
}

}

TEST_CASE("a minimum on an absent plain container is refused", "[schema][absent_anchor]")
{
    check_refused(load_values(space_with(shape::plain, credentials().exactly(1)), {{"region", "eu"}}), {"server/auth"});
    const load_result at_least = load_values(space_with(shape::plain, credentials().at_least(1)), {{"server/host", "h"}});
    REQUIRE_FALSE(at_least);
    CHECK(at_least.error().code == errc::schema_violation);
    CHECK(at_least.error().message.find("'server/auth' requires at least 1") != std::string::npos);
}

TEST_CASE("a minimum below a repeated container is checked on every existing instance", "[schema][absent_anchor]")
{
    const config_space space = space_with(shape::repeated, credentials().exactly(1));
    CHECK(outcome(load_values(space, {{"region", "eu"}})) == "loaded region=eu");
    check_refused(load_values(space, {{"server[0]/host", "h"}, {"server[1]/auth/token", "t"}}), {"server[0]/auth"});
    check_refused(load_values(space, {{"server[0]/host", "h"}, {"server[1]/host", "i"}}), {"server[0]/auth", "server[1]/auth"});
}

TEST_CASE("a minimum below a keyed container is checked once an instance is selected", "[schema][absent_anchor]")
{
    const config_space space = space_with(shape::keyed, credentials().exactly(1));
    CHECK(outcome(load_values(space, {{"region", "eu"}})) == "loaded region=eu");
    check_refused(load_values(space, {{"server/a/host", "h"}}), {"server/auth"});
    CHECK(outcome(load_values(space, {{"server/a/auth/token", "t"}, {"server/b/host", "h"}}, {.selection = "a"})) == "loaded server/auth/token=t");
}

TEST_CASE("a minimum anchored at the multiplied container counts existing instances only", "[schema][absent_anchor]")
{
    const constraint_group group = exclusion_group("credentials", anchor::keyspace("server")).members({"host", "auth"}).exactly(1);
    for(const shape server : {shape::repeated, shape::keyed})
        CHECK(outcome(load_values(space_with(server, group), {{"region", "eu"}})) == "loaded region=eu");
    check_refused(load_values(space_with(shape::keyed, group), {{"server/a/name", "a"}}), {"server"});
}

TEST_CASE("a minimum at a root that holds the primary key needs an instance", "[schema][absent_anchor]")
{
    config_space_builder builder;
    for(const schema_element &each : {primary_key_element("name", anchor::root()), element("token", anchor::root()), element("cert", anchor::root())})
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_constraint_group(exclusion_group("credentials", anchor::root()).members({"token", "cert"}).exactly(1)));
    const config_space space = builder_result_test::built(builder);
    CHECK(outcome(load_values(space, {})) == "loaded");
    check_refused(load_values(space, {{"a/name", "a"}}), {""});
    CHECK(outcome(load_values(space, {{"a/token", "t"}})) == "loaded token=t");
}

TEST_CASE("a minimum accepts an ordinal on a repeated container and no other", "[schema][absent_anchor]")
{
    const config_space plain = space_with(shape::plain, credentials().exactly(1));
    check_indexed(load_values(plain, {{"server/auth[0]/token", "t"}, {"server/auth[1]/cert", "c"}}), {"server/auth[0]/token", "server/auth[1]/cert"}, "server/auth");
    check_indexed(load_values(plain, {{"server[0]/auth/token", "t"}}), {"server[0]/auth/token"}, "server");
    const config_space repeated = space_with(shape::repeated, credentials().exactly(1));
    check_indexed(load_values(repeated, {{"server[0]/auth[0]/token", "t"}}), {"server[0]/auth[0]/token"}, "server/auth");
    CHECK(outcome(load_values(repeated, {{"server[0]/auth/token", "t"}})) == "loaded server[0]/auth/token=t");
}

TEST_CASE("a maximum and a validator look at a present container only", "[schema][absent_anchor]")
{
    CHECK(outcome(load_values(space_with(shape::plain, credentials().at_most(0)), {{"server/host", "h"}})) == "loaded server/host=h");

    int32_t                calls = 0;
    const constraint_group group = validate_group("credentials", anchor::keyspace("server/auth"), [&calls](const config_node &) -> expected<void, std::string>
                                                  { ++calls; return nucleus::unexpected(std::string("no")); });
    const config_space     space = space_with(shape::plain, group);
    CHECK(outcome(load_values(space, {{"server/host", "h"}})) == "loaded server/host=h");
    CHECK(calls == 0);
    CHECK_FALSE(load_values(space, {{"server/auth/token", "t"}}));
    CHECK(calls == 1);
}
