#include "known_failing/load_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

std::string outcome_of(const std::string &path)
{
    const config_space space = sealed_space({element("server", anchor::root()),
                                             primary_key_element("name", anchor::keyspace("server")),
                                             element("port", anchor::keyspace("server"))});
    return outcome(load_values(space, {{path, "80"}}));
}

}

TEST_CASE("an undeclared field of a keyed instance is refused", "[known_failing][schema][!shouldfail]")
{
    REQUIRE(outcome_of("server/prot") == "schema_violation");
}

TEST_CASE("a declared field of a keyed instance loads and a misspelled container is refused", "[schema]")
{
    REQUIRE(outcome_of("server/port") == "loaded server/port=80");
    REQUIRE(outcome_of("servr/port") == "schema_violation");
}
