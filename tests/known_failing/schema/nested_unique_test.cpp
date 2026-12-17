#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

struct shared_value
{
    std::vector<schema_element> elements;
    std::string                 first;
    std::string                 second;
};

shared_value shared_by_nodes(const std::string &level)
{
    std::vector<schema_element> elements{repeated_element("node", anchor::root())};
    if(!level.empty())
        elements.push_back(element("endpoint", anchor::keyspace("node")));
    elements.push_back(unique_element("port", anchor::keyspace("node" + level)));
    return {elements, "node[0]" + level + "/port", "node[1]" + level + "/port"};
}

shared_value shared_by_routes_of_a_node(const std::string &level)
{
    std::vector<schema_element> elements{element("cluster", anchor::root()),
                                         repeated_element("node", anchor::keyspace("cluster")),
                                         repeated_element("route", anchor::keyspace("cluster/node"))};
    if(!level.empty())
        elements.push_back(element("endpoint", anchor::keyspace("cluster/node/route")));
    elements.push_back(unique_element("port", anchor::keyspace("cluster/node/route" + level)));
    return {elements, "cluster/node[0]/route[0]" + level + "/port", "cluster/node[0]/route[1]" + level + "/port"};
}

std::vector<shared_value> inputs_below(const std::string &level)
{
    return {shared_by_nodes(level), shared_by_routes_of_a_node(level)};
}

load_result load_both(const shared_value &input, const std::string &first, const std::string &second)
{
    return load_values(sealed_space(input.elements), {{input.first, first}, {input.second, second}});
}

bool names(const std::string &message, const std::string &path)
{
    return message.find("'" + path + "'") != std::string::npos;
}

// Every input that is not refused as a schema violation naming both paths.
std::vector<std::string> undetected_below(const std::string &level)
{
    std::vector<std::string> undetected;
    for(const shared_value &input : inputs_below(level))
    {
        const load_result result = load_both(input, "1", "1");
        if(result)
            undetected.push_back(outcome(result));
        else if(result.error().code != errc::schema_violation || !names(result.error().message, input.first) || !names(result.error().message, input.second))
            undetected.push_back(result.error().message);
    }
    return undetected;
}

}

TEST_CASE("a unique field below a plain level is distinct across instances", "[known_failing][schema][!shouldfail]")
{
    REQUIRE(undetected_below("/endpoint") == std::vector<std::string>{});
}

TEST_CASE("a unique field directly below an instance is distinct across instances", "[schema]")
{
    REQUIRE(undetected_below("") == std::vector<std::string>{});
}

TEST_CASE("distinct values of a unique field below a plain level load", "[schema]")
{
    for(const shared_value &input : inputs_below("/endpoint"))
        REQUIRE(outcome(load_both(input, "1", "2")) == "loaded " + input.first + "=1 " + input.second + "=2");
}
