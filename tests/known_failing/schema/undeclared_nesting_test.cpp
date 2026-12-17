#include "known_failing/load_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

load_result load_at(const std::string &path)
{
    const config_space space = sealed_space({element("server", anchor::root()),
                                             primary_key_element("name", anchor::keyspace("server")),
                                             element("port", anchor::keyspace("server"))});
    return load_values(space, {{path, "80"}});
}

}

TEST_CASE("undeclared nesting beneath a keyed container is refused", "[schema]")
{
    const load_result refused = load_at("server/x/y/z/port");
    REQUIRE(outcome(refused) == "schema_violation");
    REQUIRE(refused.error().message.find("/y/") != std::string::npos);
    REQUIRE(refused.error().message.find("is not declared by the schema") != std::string::npos);
}

TEST_CASE("one key segment beneath a keyed container loads and nesting beneath an undeclared container is refused", "[schema]")
{
    REQUIRE(outcome(load_at("server/x/port")) == "loaded server/port=80");
    REQUIRE(outcome(load_at("servr/x/y/z/port")) == "schema_violation");
}
