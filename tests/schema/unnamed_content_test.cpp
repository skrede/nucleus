#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"
#include "nucleus/schema/constraint_group.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

const anchor below_server = anchor::keyspace("cluster/server");
const anchor below_node   = anchor::keyspace("cluster/server/node");

// cluster / {server (keyed by name) / {host, auth / {token, cert}, node[] / {host, tls / cert}}, server2[] / {host, auth / token}}
config_space_builder declared()
{
    const anchor         cluster     = anchor::keyspace("cluster");
    const anchor         below_auth  = anchor::keyspace("cluster/server/auth");
    const anchor         below_other = anchor::keyspace("cluster/server2");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", cluster), primary_key_element("name", below_server), element("host", below_server),
                                      element("auth", below_server), element("token", below_auth), element("cert", below_auth), repeated_element("node", below_server),
                                      element("host", below_node), element("tls", below_node), element("cert", anchor::keyspace("cluster/server/node/tls")),
                                      repeated_element("server2", cluster), element("host", below_other), element("auth", below_other), element("token", anchor::keyspace("cluster/server2/auth"))})
        REQUIRE(builder.register_element(each));
    return builder;
}

config_space minimum_at(const std::string &container, const std::vector<std::string> &members)
{
    config_space_builder builder = declared();
    REQUIRE(builder.register_constraint_group(exclusion_group("credentials", anchor::keyspace(container)).members(members).exactly(1)));
    return builder_result_test::built(builder);
}

std::string none_active(const std::string &instance)
{
    return "constraint group 'credentials' on '" + instance + "' requires exactly 1 active member(s) but 0 are active: none";
}

void check_refused(const load_result &result, const std::string &reason)
{
    INFO(outcome(result));
    REQUIRE_FALSE(result);
    CHECK(result.error().code == errc::schema_violation);
    CHECK(result.error().message == "schema validation failed:\n  - " + reason);
}

}

TEST_CASE("a minimum does not count the content that names no instance as one that lacks a member", "[schema][unnamed_content]")
{
    const config_space space = minimum_at("cluster/server/auth", {"token", "cert"});
    CHECK(outcome(load_values(space, {{"cluster/server/host", "h"}, {"cluster/server[0]/auth/cert", "c"}})) == "loaded cluster/server/host=h cluster/server[0]/auth/cert=c");
    check_refused(load_values(space, {{"cluster/server/host", "h"}, {"cluster/server[0]/auth/cert", "c"}, {"cluster/server[1]/name", "b"}}), none_active("cluster/server[1]/auth"));
    check_refused(load_values(space, {{"cluster/server/host", "h"}}), none_active("cluster/server/auth"));
    CHECK(outcome(load_values(space, {{"cluster/server/host", "h"}, {"cluster/server/a/auth/cert", "c"}})) == "loaded cluster/server/auth/cert=c cluster/server/host=h");
}

TEST_CASE("a minimum does not refuse an instance for what the content that names none may supply", "[schema][unnamed_content]")
{
    const config_space space = minimum_at("cluster/server/auth", {"token", "cert"});
    CHECK(load_values(space, {{"cluster/server/auth/token", "t"}, {"cluster/server[0]/host", "h"}}));
    CHECK(load_values(space, {{"cluster/server/auth/token", "t"}, {"cluster/server[0]/auth/cert", "c"}, {"cluster/server[1]/host", "h"}}));
}

TEST_CASE("a minimum below a nested container treats the content that names no instance the same way", "[schema][unnamed_content]")
{
    const config_space space = minimum_at("cluster/server/node/tls", {"cert"});
    CHECK(load_values(space, {{"cluster/server/node[0]/host", "h"}, {"cluster/server[0]/host", "i"}}));
    CHECK(load_values(space, {{"cluster/server/node[0]/tls/cert", "c"}, {"cluster/server[0]/node[0]/host", "h"}}));
    check_refused(load_values(space, {{"cluster/server/node[0]/tls/cert", "c"}, {"cluster/server[0]/node[1]/host", "h"}}), none_active("cluster/server[0]/node[1]/tls"));
    check_refused(load_values(space, {{"cluster/server/node[0]/host", "h"}}), none_active("cluster/server/node[0]/tls"));
}

TEST_CASE("a container whose name begins like the keyed one keeps its own minimum", "[schema][unnamed_content]")
{
    const config_space space = minimum_at("cluster/server2/auth", {"token"});
    check_refused(load_values(space, {{"cluster/server[0]/host", "h"}, {"cluster/server2[0]/host", "i"}}), none_active("cluster/server2[0]/auth"));
}

TEST_CASE("a required field beside content that names no instance", "[schema][unnamed_content]")
{
    config_space_builder builder = declared();
    REQUIRE(builder.register_element(required_element("port", below_server)));
    const config_space space = builder_result_test::built(builder);
    CHECK(load_values(space, {{"cluster/server/host", "h"}, {"cluster/server[0]/port", "1"}}));
    CHECK(load_values(space, {{"cluster/server/port", "1"}, {"cluster/server[0]/host", "h"}, {"cluster/server[1]/host", "i"}}));
    check_refused(load_values(space, {{"cluster/server/host", "h"}, {"cluster/server[0]/port", "1"}, {"cluster/server[1]/name", "b"}}), "required field 'cluster/server[1]/port' is missing");
}

TEST_CASE("a required field of a nested instance is checked in the content that names no instance too", "[schema][unnamed_content]")
{
    config_space_builder builder = declared();
    REQUIRE(builder.register_element(required_element("port", below_node)));
    check_refused(load_values(builder_result_test::built(builder), {{"cluster/server/node[0]/host", "h"}, {"cluster/server[0]/host", "i"}}), "required field 'cluster/server/node[0]/port' is missing");
}

TEST_CASE("an identifier of the content that names no instance competes with those of every instance", "[schema][unnamed_content]")
{
    config_space_builder builder = declared();
    for(const std::string name : {"route", "path"})
    {
        REQUIRE(builder.register_element(repeated_element(name, below_server)));
        REQUIRE(builder.register_element(element("id", anchor::keyspace("cluster/server/" + name))));
    }
    REQUIRE(builder.register_identity_group(identity_group("ids", below_server).members({"route", "path"}).field("id")));
    const config_space space = builder_result_test::built(builder);
    check_refused(load_values(space, {{"cluster/server/route[0]/id", "r"}, {"cluster/server[0]/path[0]/id", "r"}}),
                  "identity group 'ids': identifier 'id'='r' is not unique within the slice -- declared by 'cluster/server/route[0]/id' (element-type 'route'), "
                  "'cluster/server[0]/path[0]/id' (element-type 'path')");
    CHECK(load_values(space, {{"cluster/server/route[0]/id", "q"}, {"cluster/server[0]/path[0]/id", "r"}, {"cluster/server[1]/path[0]/id", "r"}}));
}
