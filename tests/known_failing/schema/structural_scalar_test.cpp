#include "known_failing/load_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

std::vector<schema_element> server_with_port()
{
    return {element("cluster", anchor::root()),
            element("server", anchor::keyspace("cluster")),
            element("port", anchor::keyspace("cluster/server"))};
}

std::vector<schema_element> keyed_server_with_port()
{
    std::vector<schema_element> elements = server_with_port();
    elements.push_back(primary_key_element("name", anchor::keyspace("cluster/server")));
    return elements;
}

std::vector<std::string> outcomes_without_and_with_a_key(const std::string &path)
{
    std::vector<std::string> outcomes;
    for(const std::vector<schema_element> &elements : {server_with_port(), keyed_server_with_port()})
    {
        const load_result result = load_values(sealed_space(elements), {{path, "80"}});
        outcomes.push_back(result ? outcome(result) : "refused");
    }
    return outcomes;
}

}

TEST_CASE("a scalar on a structural node is refused", "[known_failing][schema][!shouldfail]")
{
    REQUIRE(outcomes_without_and_with_a_key("cluster/server") == std::vector<std::string>{"refused", "refused"});
}

TEST_CASE("a scalar on a leaf below the same structural node loads", "[schema]")
{
    const std::string loaded = "loaded cluster/server/port=80";
    REQUIRE(outcomes_without_and_with_a_key("cluster/server/port") == std::vector<std::string>{loaded, loaded});
}
