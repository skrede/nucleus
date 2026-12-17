#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

const load_options select_a{.selection = "a"};

config_space servers_with(const schema_element &profile, const schema_element &field)
{
    return sealed_space({element("cluster", anchor::root()),
                         element("server", anchor::keyspace("cluster")),
                         primary_key_element("name", anchor::keyspace("cluster/server")),
                         profile,
                         field});
}

config_space servers_with_a_profile()
{
    return servers_with(element("profile", anchor::keyspace("cluster/server")), unique_element("name", anchor::keyspace("cluster/server/profile")));
}

void check_refused(const load_result &result, const std::string &message)
{
    INFO(outcome(result));
    REQUIRE_FALSE(result);
    CHECK(result.error().code == errc::layering_violation);
    CHECK(result.error().message == message);
}

}

TEST_CASE("keyed instances sharing a unique value below a plain level are refused", "[schema][unique]")
{
    check_refused(load_values(servers_with_a_profile(), {{"cluster/server/a/profile/name", "demo"}, {"cluster/server/b/profile/name", "demo"}}, select_a),
                  "unique field 'profile/name' in container 'cluster/server' has duplicate value 'demo' across instances: 'a', 'b'");
}

TEST_CASE("keyed instances with distinct unique values below a plain level load", "[schema][unique]")
{
    const config_space space = servers_with_a_profile();
    CHECK(outcome(load_values(space, {{"cluster/server/a/profile/name", "demo"}, {"cluster/server/b/profile/name", "spare"}}, select_a)) == "loaded cluster/server/profile/name=demo");
    CHECK(outcome(load_values(space, {{"cluster/server/profile/name", "demo"}, {"cluster/server/a/profile/name", "demo"}})) == "loaded cluster/server/profile/name=demo");
}

TEST_CASE("keyed instances sharing a unique value directly in the container are refused", "[schema][unique]")
{
    const config_space space = servers_with(element("profile", anchor::keyspace("cluster/server")), unique_element("port", anchor::keyspace("cluster/server")));
    check_refused(load_values(space, {{"cluster/server/a/port", "80"}, {"cluster/server/b/port", "80"}}, select_a),
                  "unique field 'port' in container 'cluster/server' has duplicate value '80' across instances: 'a', 'b'");
}

TEST_CASE("instances keyed at the root sharing a unique value are refused", "[schema][unique]")
{
    const config_space space = sealed_space({primary_key_element("name", anchor::root()),
                                             element("profile", anchor::root()),
                                             unique_element("port", anchor::root()),
                                             unique_element("name", anchor::keyspace("profile"))});
    check_refused(load_values(space, {{"a/profile/name", "demo"}, {"b/profile/name", "demo"}}, select_a),
                  "unique field 'profile/name' in container '' has duplicate value 'demo' across instances: 'a', 'b'");
    check_refused(load_values(space, {{"a/port", "80"}, {"b/port", "80"}}, select_a),
                  "unique field 'port' in container '' has duplicate value '80' across instances: 'a', 'b'");
}

TEST_CASE("a unique field in a repeated container is not compared across keyed instances", "[schema][unique]")
{
    const config_space space = servers_with(repeated_element("route", anchor::keyspace("cluster/server")), unique_element("port", anchor::keyspace("cluster/server/route")));
    CHECK(outcome(load_values(space, {{"cluster/server/a/route[0]/port", "80"}, {"cluster/server/b/route[0]/port", "80"}}, select_a)) == "loaded cluster/server/route[0]/port=80");
}
