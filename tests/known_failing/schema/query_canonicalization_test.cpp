#include "known_failing/load_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

config_space keyed_server_space()
{
    config_space_builder builder;
    REQUIRE(builder.register_element(element("cluster", anchor::root())));
    REQUIRE(builder.register_element(element("server", anchor::keyspace("cluster"))));
    REQUIRE(builder.register_element(primary_key_element("name", anchor::keyspace("cluster/server"))));
    REQUIRE(builder.register_element(element("port", anchor::keyspace("cluster/server"))));
    REQUIRE(builder.register_schema("cluster/server/meta"));
    return builder_result_test::built(builder);
}

}

TEST_CASE("the query context canonicalizes a path as the schema does", "[known_failing][schema][!shouldfail]")
{
    REQUIRE(keyed_server_space().query_context().canonicalize("cluster/server/meta") == "cluster/server/meta");
}

TEST_CASE("the schema keeps the same path and the query context keeps a declared element", "[schema]")
{
    const config_space space = keyed_server_space();
    REQUIRE(outcome(load_values(space, {{"cluster/server/a/meta", "m"}}, {.selection = "a"})) == "loaded cluster/server/meta=m");
    REQUIRE(space.query_context().canonicalize("cluster/server/port") == "cluster/server/port");
    REQUIRE(space.query_context().canonicalize("cluster/server/a/port") == "cluster/server/port");
}
