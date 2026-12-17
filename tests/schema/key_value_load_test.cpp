#include "support/environment_test_support.h"

#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/env/env_source.h"

#include "nucleus/argv/argv_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

const load_options select_a{.selection = "a"};

const std::string holds_a_separator = "holds the path separator '/'";
const std::string collides          = "collides with a declared element of the same name";
const std::string shaped_like_one   = "is shaped like a repeated-instance ordinal ('[n]')";

config_space servers()
{
    return sealed_space({element("cluster", anchor::root()),
                         element("server", anchor::keyspace("cluster")),
                         primary_key_element("name", anchor::keyspace("cluster/server")),
                         element("port", anchor::keyspace("cluster/server"))});
}

void check_refused(const load_result &result, const std::vector<std::string> &parts)
{
    INFO(outcome(result));
    CHECK_FALSE(result);
    if(result)
        return;
    CHECK(result.error().code == errc::schema_violation);
    for(const std::string &part : parts)
    {
        CAPTURE(result.error().message, part);
        CHECK(result.error().message.find(part) != std::string::npos);
    }
}

void check_refused_from_every_source(const std::string &key, const std::string &reason)
{
    const config_space space = servers();
    const std::string  named = "primary-key value '" + key + "' in container 'cluster/server' " + reason;
    check_refused(load_config(space, source_stack{runtime_source({{"cluster/server/name", key}})}), {named});
    check_refused(load_config(space, source_stack{runtime_source({{"cluster/server/port", "1"}}), env_source({{"cluster/server/name", key}})}), {named});
    check_refused(load_config(space, source_stack{argv_source({"--cluster-server-name=" + key})}), {named});
    check_refused(load_values(space, {{"cluster/server/a/name", key}}, select_a), {named});
}

load_result load_overridden(const std::string &key)
{
    return load_config(servers(), source_stack{runtime_source({{"cluster/server/a/name", "a"}, {"cluster/server/a/port", "1"}}), argv_source({"--cluster-server-name=" + key})}, select_a);
}

}

TEST_CASE("a flat key value that cannot name an instance is refused", "[schema][key]")
{
    check_refused_from_every_source("a/b", holds_a_separator);
    check_refused_from_every_source("port", collides);
    check_refused_from_every_source("x[0]", shaped_like_one);
}

TEST_CASE("a key value below an indexed container is held to the same rule", "[schema][key]")
{
    check_refused(load_values(servers(), {{"cluster/server[0]/name", "port"}}), {"primary-key value 'port' in container 'cluster/server' " + collides});
}

TEST_CASE("a key written in the path has to agree with the key field", "[schema][key]")
{
    const config_space space = servers();
    check_refused(load_values(space, {{"cluster/server/a/name", "b"}}, select_a), {"primary-key value 'b' at 'cluster/server/a/name' disagrees with the instance 'a' it is written in"});
    check_refused(load_values(space, {{"cluster/server/a/name", ""}}, select_a), {"primary-key value '' at 'cluster/server/a/name' disagrees with the instance 'a' it is written in"});
    CHECK(outcome(load_values(space, {{"cluster/server/a/name", "a"}})) == "loaded cluster/server/name=a");
    CHECK(outcome(load_values(space, {{"cluster/server/name", ""}})) == "loaded cluster/server/name=");
}

TEST_CASE("a key anchored at the root is held to the same rule", "[schema][key]")
{
    const config_space space = sealed_space({primary_key_element("name", anchor::root()), element("port", anchor::root())});
    check_refused(load_values(space, {{"name", "port"}}), {"primary-key value 'port' in container '' " + collides});
    check_refused(load_values(space, {{"a/name", "b"}}), {"primary-key value 'b' at 'a/name' disagrees with the instance 'a' it is written in"});
    CHECK(outcome(load_values(space, {{"a/name", "a"}, {"a/port", "1"}})) == "loaded name=a port=1");
}

TEST_CASE("a disagreeing key is refused in an instance that is not selected", "[schema][key]")
{
    check_refused(load_values(servers(), {{"cluster/server/a/name", "a"}, {"cluster/server/b/name", "c"}}, select_a), {"'c'", "the instance 'b'"});
}

TEST_CASE("a key value is judged after its tokens expand", "[schema][key]")
{
    const config_space space = servers();
    environment_test::set_variable("NUCLEUS_TEST_KEY", "/srv/a");
    check_refused(load_values(space, {{"cluster/server/name", "${env.NUCLEUS_TEST_KEY}"}}), {"primary-key value '/srv/a' in container 'cluster/server' " + holds_a_separator});
    environment_test::set_variable("NUCLEUS_TEST_KEY", "web");
    CHECK(outcome(load_values(space, {{"cluster/server/name", "${env.NUCLEUS_TEST_KEY}"}})) == "loaded cluster/server/name=web");
    CHECK(outcome(load_values(space, {{"cluster/server/web/name", "${env.NUCLEUS_TEST_KEY}"}})) == "loaded cluster/server/name=web");
    check_refused(load_values(space, {{"cluster/server/a/name", "${env.NUCLEUS_TEST_KEY}"}}), {"'web'", "the instance 'a'"});
}

TEST_CASE("a flag cannot rename the selected instance", "[schema][key]")
{
    check_refused(load_overridden("port"), {"primary-key value 'port' in container 'cluster/server' " + collides});
    CHECK(outcome(load_overridden("other")) == "layering_violation");
}

TEST_CASE("every refused key value of a load is reported at once", "[schema][key]")
{
    const load_result result = load_values(servers(), {{"cluster/server/a/name", "b"}, {"cluster/server/name", "a/b"}}, select_a);
    INFO(outcome(result));
    REQUIRE_FALSE(result);
    CHECK(result.error().message == "schema validation failed:"
                                    "\n  - primary-key value 'b' at 'cluster/server/a/name' disagrees with the instance 'a' it is written in"
                                    "\n  - primary-key value 'a/b' in container 'cluster/server' holds the path separator '/'");
}

TEST_CASE("a refused key value wins over a later malformed path", "[schema][key]")
{
    check_refused(load_values(servers(), {{"cluster/server/name", "a/b"}, {"cluster//port", "1"}}), {"'a/b'"});
    CHECK(outcome(load_values(servers(), {{"cluster/server/name", "a"}, {"cluster//port", "1"}})) == "malformed_source");
}

TEST_CASE("a key value with control characters cannot forge a message line", "[schema][key]")
{
    const load_result result = load_values(servers(), {{"cluster/server/a/name", "b\n  - forged\x1b[2J"}}, select_a);
    check_refused(result, {"\\x1b[2J", "the instance 'a'"});
    REQUIRE_FALSE(result);
    CHECK(result.error().message.find('\x1b') == std::string::npos);
    CHECK(result.error().message.find("\n  - forged") == std::string::npos);
}

TEST_CASE("a refused key value leaves nothing behind for the next load", "[schema][key]")
{
    const config_space space = servers();
    check_refused(load_values(space, {{"cluster/server/name", "a/b"}}), {"'a/b'"});
    CHECK(outcome(load_values(space, {{"cluster/server/name", "web"}, {"cluster/server/port", "80"}})) == "loaded cluster/server/name=web cluster/server/port=80");
}
