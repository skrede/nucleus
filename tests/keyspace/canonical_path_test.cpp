#include "nucleus/keyspace/canonical_path.h"

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <string_view>

using namespace nucleus;

namespace {

struct declared_schema
{
    std::set<std::string> keyed;
    std::set<std::string> nodes;
};

declared_schema keyed_server()
{
    return {.keyed = {"cluster/server"},
            .nodes = {"cluster", "cluster/server", "cluster/server/name", "cluster/server/port", "cluster/server/route", "cluster/server/route/port"}};
}

canonical_path canonical_of(std::string_view path, const declared_schema &schema)
{
    return canonical_path_of(
            path, [&](const std::string &container)
            { return schema.keyed.contains(container); },
            [&](const std::string &node)
            { return schema.nodes.contains(node); });
}

void check(const canonical_path &at, std::string_view declared, std::string_view unified, std::string_view key, bool ends_in_key)
{
    CHECK(at.declared == declared);
    CHECK(at.unified == unified);
    CHECK(at.key == key);
    CHECK(at.ends_in_key == ends_in_key);
}

}

TEST_CASE("a path beneath a keyed container loses its key and nothing else", "[canonical_path]")
{
    const declared_schema schema = keyed_server();

    SECTION("a declared child is not a key")
    {
        check(canonical_of("cluster/server/route/port", schema), "cluster/server/route/port", "cluster/server/route/port", "", false);
    }

    SECTION("a key")
    {
        check(canonical_of("cluster/server/a/port", schema), "cluster/server/port", "cluster/server/port", "a", false);
    }

    SECTION("two undeclared segments in a row")
    {
        check(canonical_of("cluster/server/a/b/port", schema), "cluster/server/b/port", "cluster/server/b/port", "a", false);
    }

    SECTION("a path that ends in the key")
    {
        check(canonical_of("cluster/server/a", schema), "cluster/server", "cluster/server", "a", true);
    }

    SECTION("a path that ends in an undeclared segment after the key")
    {
        check(canonical_of("cluster/server/a/prot", schema), "cluster/server/prot", "cluster/server/prot", "a", false);
    }

    SECTION("an undeclared segment away from a keyed container")
    {
        check(canonical_of("cluster/node/port", schema), "cluster/node/port", "cluster/node/port", "", false);
    }
}

TEST_CASE("an ordinal is stripped from the declared form and kept in the unified form", "[canonical_path]")
{
    const declared_schema schema = keyed_server();

    SECTION("after the key")
    {
        check(canonical_of("cluster/server/a/route[2]/port", schema), "cluster/server/route/port", "cluster/server/route[2]/port", "a", false);
    }

    SECTION("before the key")
    {
        check(canonical_of("cluster/server[1]/a/port", schema), "cluster/server/port", "cluster/server[1]/port", "a", false);
    }

    SECTION("on an element that does not repeat")
    {
        check(canonical_of("cluster/server[0]/port", schema), "cluster/server/port", "cluster/server[0]/port", "", false);
    }
}

TEST_CASE("a container keyed at the root and an empty path", "[canonical_path]")
{
    const declared_schema schema{.keyed = {""}, .nodes = {"name", "port"}};

    SECTION("a key at the root")
    {
        check(canonical_of("a/port", schema), "port", "port", "a", false);
    }

    SECTION("a declared child of the root")
    {
        check(canonical_of("port", schema), "port", "port", "", false);
    }

    SECTION("nothing but the key")
    {
        check(canonical_of("a", schema), "", "", "a", true);
    }

    SECTION("an empty path")
    {
        check(canonical_of("", schema), "", "", "", false);
    }
}

TEST_CASE("a segment joins an empty path without a separator", "[canonical_path]")
{
    REQUIRE(extended_path("", "cluster") == "cluster");
    REQUIRE(extended_path("cluster", "server") == "cluster/server");
}
