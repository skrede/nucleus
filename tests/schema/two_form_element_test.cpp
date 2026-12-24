#include "argv/plain_ordinal_test_support.h"

#include "nucleus/strain_scope.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/schema/schema.h"

#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace nucleus;
using namespace nucleus::plain_ordinal_test;

namespace {

// One layer gives the port of the route `x` through `a` and without naming it.
const values both{{"server/a/route[0]/id", "x"}, {"server/a/route[0]/port", "1"}, {"server/route[0]/port", "2"}};
const values same_route{{"server/route[0]/id", "x"}};
const values own_route{{"server/a/route[0]/id", "x"}, {"server/a/route[0]/method", "m"}};

std::string twice(const std::string &leaf, const std::string &source = "stack[0]")
{
    return "layering_violation: source '" + source + "' gives 'cluster/server/" + leaf + "' twice: through the instance 'a' and without naming it";
}

template<typename... Layers>
std::string merged(merge_mode mode, Layers... layers)
{
    return loaded(ordinal_space(mode), {.selection = "a", .scope = until_next}, std::move(layers)...);
}

template<typename... Values>
std::string by_key(const Values &...layers)
{
    return merged(merge_mode::replace_by_key, runtime_layer(layers)...);
}

source_handle document(const std::string &servers)
{
    return source_handle(xml_source::from(xml_source_options::of_string("<cluster>" + servers + "</cluster>")));
}

}

// docs/api-using.md, the keying model: the refusal falls away when a higher layer replaces the route.
TEST_CASE("a field that one layer gives in both forms goes with the element that a higher layer replaces", "[schema][strain][keyed]")
{
    CHECK(by_key(both, same_route) == "loaded route[0]/id=x");
    CHECK(by_key(both, own_route) == "loaded route[0]/id=x route[0]/method=m");
    CHECK(by_key(values{{"server/a/route[0]/id", "x"}, {"server/a/route[0]/hop[0]/via", "p"}, {"server/route[0]/hop[0]/via", "q"}}, same_route) == "loaded route[0]/id=x");
    CHECK(merged(merge_mode::replace_by_key, runtime_layer(both), argv_layer({"--cluster-server-route[0]-id=x", "--cluster-server-route[0]-port=9"})) == "loaded route[0]/id=x route[0]/port=9");
    CHECK(merged(merge_mode::replace_by_key, runtime_layer(both), document("<server name=\"a\"><route><id>x</id></route></server>")) == "loaded name=a route[0]/id=x");
}

TEST_CASE("a field that one layer gives in both forms is refused while its element loads", "[schema][strain][keyed]")
{
    CHECK(by_key(both) == twice("route[0]/port"));
    CHECK(by_key(both, values{{"server/route[0]/id", "y"}}) == twice("route[0]/port"));
    CHECK(by_key(same_route, both) == twice("route[0]/port", "stack[1]"));
    CHECK(by_key(values{{"server/a/route[0]/id", "x"}, {"server/a/route[0]/hop[0]/via", "p"}, {"server/route[0]/hop[0]/via", "q"}}) == twice("route[0]/hop[0]/via"));
    CHECK(merged(merge_mode::replace_by_key, runtime_layer(both), argv_layer({"--cluster-server-route-0-port=9"})) == twice("route[0]/port"));
    values repeated = both;
    repeated.emplace_back("server/route[1]/id", "x");
    CHECK(by_key(repeated) == twice("route[0]/port"));
}

TEST_CASE("a layer that the scope keeps out replaces no element", "[schema][strain][keyed]")
{
    for(const strain_scope_policy scope : policies)
    {
        const std::string result = loaded(ordinal_space(merge_mode::replace_by_key), {.selection = "a", .scope = scope}, runtime_layer(both), runtime_layer(own_route));
        CHECK(result == (scope == until_next ? "loaded route[0]/id=x route[0]/method=m" : twice("route[0]/port")));
    }
}

// docs/keyed-composition.md, "Flat sources": two identifiers leave open which element a layer means.
TEST_CASE("an identifier in both forms goes with its element only if both forms agree", "[schema][strain][keyed]")
{
    const auto identified = [](const std::string &own, const std::string &bare)
    { return values{{"server/a/route[0]/id", own}, {"server/route[0]/id", bare}, {"server/a/route[0]/port", "1"}}; };
    CHECK(by_key(identified("x", "x")) == twice("route[0]/id"));
    CHECK(by_key(identified("x", "x"), same_route) == "loaded route[0]/id=x");
    for(const values &content : {identified("x", "y"), identified("y", "x")})
    {
        CHECK(by_key(content, same_route) == twice("route[0]/id"));
        CHECK(by_key(content, values{{"server/route[0]/id", "x"}, {"server/route[1]/id", "y"}}) == twice("route[0]/id"));
    }
}

TEST_CASE("unite replaces no element, so a field in both forms stays refused", "[schema][strain][keyed]")
{
    CHECK(merged(merge_mode::unite, runtime_layer(both)) == twice("route[0]/port"));
    CHECK(merged(merge_mode::unite, runtime_layer(both), runtime_layer(same_route)) == twice("route[0]/port"));
}

TEST_CASE("of two elements with a field in both forms the first that loads is reported", "[schema][strain][keyed]")
{
    const values below{{"server/a/route[0]/id", "x"}, {"server/a/route[1]/id", "y"}};
    const values faults{{"server/a/route[0]/id", "y"}, {"server/a/route[0]/port", "1"}, {"server/route[0]/port", "2"}, {"server/a/route[1]/id", "x"}, {"server/a/route[1]/port", "1"}, {"server/route[1]/port", "2"}};
    CHECK(by_key(below, faults) == twice("route[0]/port", "stack[1]"));
    CHECK(by_key(below, faults, values{{"server/route[0]/id", "y"}}) == twice("route[1]/port", "stack[1]"));
}

TEST_CASE("comparing a unique field judges a field in both forms as the load would", "[schema][strain][keyed][unique]")
{
    const values below{{"server/a/user", "1"}, {"server/route[0]/id", "x"}, {"server/route[0]/port", "2"}, {"server/b/route[0]/port", "1"}, {"server/b/user", "${rel:route[0]/port}"}};
    CHECK(by_key(below, values{{"server/route[0]/id", "x"}, {"server/route[0]/port", "1"}}) == "layering_violation: unique field 'user' in container 'cluster/server' has duplicate value '1' across instances: 'a', 'b'");
    CHECK(by_key(below) == "loaded route[0]/id=x route[0]/port=2 user=1");
}
