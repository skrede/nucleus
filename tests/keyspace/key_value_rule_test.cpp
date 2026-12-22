#include "nucleus/keyspace/key_value_rule.h"

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <optional>
#include <string_view>

using nucleus::key_value_fault;

namespace {

std::optional<std::string> fault_in_server(std::string_view key)
{
    return key_value_fault("cluster/server", key, [](const std::string &node)
                           { return std::set<std::string>{"cluster/server/port", "cluster/server/node"}.contains(node); });
}

}

TEST_CASE("a key value that holds the separator cannot name an instance", "[keyspace][key]")
{
    for(const std::string key : {"a/b", "/", "/srv/a", "port/x", "${rel:auth/user}"})
        CHECK(fault_in_server(key) == "primary-key value '" + key + "' in container 'cluster/server' holds the path separator '/'");
}

TEST_CASE("a key value that names a declared child cannot name an instance", "[keyspace][key]")
{
    for(const std::string key : {"port", "node", "node[0]", "port[3]"})
        CHECK(fault_in_server(key) == "primary-key value '" + key + "' in container 'cluster/server' collides with a declared element of the same name: a strain cannot be keyed by a sibling element's name");
}

TEST_CASE("a key value shaped like an ordinal cannot name an instance", "[keyspace][key]")
{
    CHECK(fault_in_server("x[0]") == "primary-key value 'x[0]' in container 'cluster/server' is shaped like a repeated-instance ordinal ('[n]'), which this container does not declare a repeated child at; rename the key value");
}

TEST_CASE("an empty key value names no instance", "[keyspace][key]")
{
    CHECK(fault_in_server("") == "primary-key value '' in container 'cluster/server' is empty: an empty value names no instance; give it a value or leave the entry out");
}

TEST_CASE("any other key value can name an instance", "[keyspace][key]")
{
    for(const std::string key : {"web", "webport", "Port", "x[y]", "[0]", "${env.X}"})
    {
        CAPTURE(key);
        CHECK(fault_in_server(key) == std::nullopt);
    }
}

TEST_CASE("a key value is compared with the children of the root", "[keyspace][key]")
{
    const auto is_port = [](const std::string &node)
    { return node == "port"; };
    CHECK(key_value_fault("", "web", is_port) == std::nullopt);
    CHECK(key_value_fault("", "port", is_port).value_or("").starts_with("primary-key value 'port' in container '' collides"));
}

TEST_CASE("a key value with control characters is shown escaped", "[keyspace][key]")
{
    CHECK(fault_in_server("a/\x1b[2J\n") == "primary-key value 'a/\\x1b[2J\\n' in container 'cluster/server' holds the path separator '/'");
}
