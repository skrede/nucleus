#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using entries = std::vector<std::pair<std::string, std::string>>;

const load_options select_a{.selection = "a"};

config_space servers()
{
    return sealed_space({element("cluster", anchor::root()),
                         element("server", anchor::keyspace("cluster")),
                         primary_key_element("name", anchor::keyspace("cluster/server")),
                         element("port", anchor::keyspace("cluster/server")),
                         element("auth", anchor::keyspace("cluster/server")),
                         element("user", anchor::keyspace("cluster/server/auth"))});
}

load_result load_layers(entries lower, entries higher, const load_options &options = {})
{
    return load_config(servers(), source_stack{runtime_source(std::move(lower)), runtime_source(std::move(higher))}, options);
}

void check_refused(const load_result &result, const std::string &reason)
{
    INFO(outcome(result));
    CHECK_FALSE(result);
    if(result)
        return;
    CHECK(result.error().code == errc::schema_violation);
    CHECK(result.error().message == "schema validation failed:\n  - " + reason);
}

}

TEST_CASE("a key value that refers to a legal name loads", "[schema][key]")
{
    const config_space space = servers();
    CHECK(outcome(load_values(space, {{"cluster/server/name", "${rel:auth/user}"}, {"cluster/server/auth/user", "ab"}})) == "loaded cluster/server/auth/user=ab cluster/server/name=ab");
    CHECK(outcome(load_values(space, {{"cluster/server/a/name", "${rel:port}"}, {"cluster/server/a/port", "a"}})) == "loaded cluster/server/name=a cluster/server/port=a");
}

TEST_CASE("a key value that refers to an unusable name is refused", "[schema][key]")
{
    const config_space space = servers();
    check_refused(load_values(space, {{"cluster/server/name", "${rel:port}"}, {"cluster/server/port", "a/b"}}),
                  "primary-key value 'a/b' in container 'cluster/server' holds the path separator '/'");
    check_refused(load_values(space, {{"cluster/server/name", "${server.port}"}, {"cluster/server/port", "a/b"}}),
                  "primary-key value 'a/b' in container 'cluster/server' holds the path separator '/'");
    check_refused(load_values(space, {{"cluster/server/name", "${rel:port}"}, {"cluster/server/port", "auth"}}),
                  "primary-key value 'auth' in container 'cluster/server' collides with a declared element of the same name: a strain cannot be keyed by a sibling element's name");
    check_refused(load_values(space, {{"cluster/server/a/name", "${rel:port}"}, {"cluster/server/a/port", "b"}}),
                  "primary-key value 'b' at 'cluster/server/a/name' disagrees with the instance 'a' it is written in");
}

TEST_CASE("a reference in a key value is not judged in an instance that is not selected", "[schema][key]")
{
    const entries values{{"cluster/server/a/port", "1"}, {"cluster/server/b/name", "${rel:port}"}, {"cluster/server/b/port", "a/b"}};
    CHECK(outcome(load_values(servers(), values, select_a)) == "loaded cluster/server/port=1");
    check_refused(load_values(servers(), values, {.selection = "b"}),
                  "primary-key value 'a/b' in container 'cluster/server' holds the path separator '/'");
}

TEST_CASE("the unselected instance's key does not judge the selected one", "[schema][key]")
{
    const entries values{{"cluster/server/a/name", "${rel:port}"}, {"cluster/server/a/port", "a"}, {"cluster/server/b/name", "${rel:port}"}, {"cluster/server/b/port", "b"}};
    CHECK(outcome(load_values(servers(), values, select_a)) == "loaded cluster/server/name=a cluster/server/port=a");
}

TEST_CASE("a reference in a key value that a higher layer replaces is not judged", "[schema][key]")
{
    CHECK(outcome(load_layers({{"cluster/server/name", "${rel:port}"}, {"cluster/server/port", "a/b"}}, {{"cluster/server/name", "web"}})) == "loaded cluster/server/name=web cluster/server/port=a/b");
}

TEST_CASE("a flag over a key value that holds a reference is still refused as a layering fault", "[schema][key]")
{
    const load_result result = load_layers({{"cluster/server/a/name", "${rel:port}"}, {"cluster/server/a/port", "a"}}, {{"cluster/server/name", "b"}});
    CHECK(outcome(result) == "layering_violation");
}

TEST_CASE("a key value that several layers refer to is reported once", "[schema][key]")
{
    check_refused(load_layers({{"cluster/server/name", "${rel:port}"}, {"cluster/server/port", "a/b"}}, {{"cluster/server/name", "${rel:port}"}}),
                  "primary-key value 'a/b' in container 'cluster/server' holds the path separator '/'");
}

TEST_CASE("a reference in a key value that does not resolve reports the reference", "[schema][key]")
{
    const load_result result = load_values(servers(), {{"cluster/server/name", "${rel:port}"}});
    REQUIRE_FALSE(result);
    CHECK(result.error().code == errc::unresolved_token);
    CHECK(result.error().message.find("reference resolution failed for 'cluster/server/name'") != std::string::npos);
}

TEST_CASE("a deferred key value leaves nothing behind for the next load", "[schema][key]")
{
    const config_space space = servers();
    check_refused(load_values(space, {{"cluster/server/a/name", "${rel:port}"}, {"cluster/server/a/port", "b"}}),
                  "primary-key value 'b' at 'cluster/server/a/name' disagrees with the instance 'a' it is written in");
    CHECK(outcome(load_values(space, {{"cluster/server/b/name", "b"}, {"cluster/server/b/port", "a/b"}})) == "loaded cluster/server/name=b cluster/server/port=a/b");
}
