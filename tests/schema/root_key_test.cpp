#include "known_failing/load_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

config_space space_keyed_at_the_root()
{
    return sealed_space({primary_key_element("name", anchor::root()),
                         element("port", anchor::root()),
                         element("auth", anchor::root()),
                         element("user", anchor::keyspace("auth"))});
}

}

TEST_CASE("content beneath a primary key anchored at the root is loaded", "[schema][root_key]")
{
    const config_space space = space_keyed_at_the_root();

    SECTION("the keyed form")
    {
        REQUIRE(outcome(load_values(space, {{"a/name", "a"}, {"a/port", "1"}})) == "loaded name=a port=1");
    }

    SECTION("the keyed form beneath a declared container")
    {
        REQUIRE(outcome(load_values(space, {{"a/name", "a"}, {"a/auth/user", "u"}})) == "loaded auth/user=u name=a");
    }

    SECTION("the keyed form with a selection")
    {
        const load_result result = load_values(space, {{"a/name", "a"}, {"a/port", "1"}, {"b/name", "b"}, {"b/port", "2"}}, {.selection = "b"});
        REQUIRE(outcome(result) == "loaded name=b port=2");
    }

    SECTION("the unified form")
    {
        REQUIRE(outcome(load_values(space, {{"name", "a"}, {"port", "1"}})) == "loaded name=a port=1");
    }
}

TEST_CASE("an undeclared field beneath a key at the root is refused", "[schema][root_key]")
{
    const load_result result = load_values(space_keyed_at_the_root(), {{"a/name", "a"}, {"a/prot", "1"}});
    REQUIRE(verdict_on_misspelled("prot", result) == "refused, naming prot");
}
