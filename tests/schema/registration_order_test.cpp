#include "support/builder_result_test_support.h"

#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/constraint_group.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <algorithm>

using namespace nucleus;

namespace {

void check_refused(const registration_result &result, const std::vector<std::string> &named)
{
    REQUIRE_FALSE(result);
    CHECK(result.error().code == errc::rejected_registration);
    for(const std::string &text : named)
    {
        CAPTURE(text, result.error().message);
        CHECK(result.error().message.find(text) != std::string::npos);
    }
}

config_space_builder builder_with(const std::vector<schema_element> &elements, const std::vector<std::string> &paths = {})
{
    config_space_builder builder;
    for(const std::string &path : paths)
        REQUIRE(builder.register_schema(path));
    for(const schema_element &each : elements)
        REQUIRE(builder.register_element(each));
    return builder;
}

config_space_builder builder_with_keyed_server()
{
    return builder_with({element("server", anchor::root()), primary_key_element("name", anchor::keyspace("server"))});
}

registration_result register_bound(constraint_group (exclusion_group::*bound)(std::size_t), std::size_t count)
{
    config_space_builder builder = builder_with({element("eager", anchor::root()), element("lru", anchor::root()), element("ttl", anchor::root())});
    exclusion_group      group("cache_policy", anchor::root());
    return builder.register_constraint_group((group.members({"eager", "lru", "ttl"}).*bound)(count));
}

}

TEST_CASE("a primary key beneath a repeated container is refused in either order", "[schema][registration_order]")
{
    const schema_element key      = primary_key_element("name", anchor::keyspace("cluster/node"));
    const schema_element repeated = repeated_element("node", anchor::keyspace("cluster"));

    SECTION("the key first")
    {
        config_space_builder builder = builder_with({key}, {"cluster/node"});
        check_refused(builder.register_element(repeated), {"'node' cannot be repeated", "'cluster/node/name'"});
    }

    SECTION("the key first, two levels beneath")
    {
        config_space_builder builder = builder_with({key}, {"cluster/node"});
        check_refused(builder.register_element(repeated_element("cluster", anchor::root())), {"'cluster' cannot be repeated", "'cluster/node/name'"});
    }

    SECTION("the repeated container first")
    {
        config_space_builder builder = builder_with({element("cluster", anchor::root()), repeated});
        check_refused(builder.register_element(key), {"'name' is a primary key", "'cluster/node'"});
    }
}

TEST_CASE("a repeated container beside a primary key is accepted", "[schema][registration_order]")
{
    config_space_builder builder = builder_with({primary_key_element("name", anchor::keyspace("cluster/node"))}, {"cluster/node"});
    CHECK(builder.register_element(repeated_element("route", anchor::keyspace("cluster/node"))));
    CHECK(builder.register_element(repeated_element("nodes", anchor::keyspace("cluster"))));
}

TEST_CASE("a required element takes no child in either order", "[schema][registration_order]")
{
    SECTION("a path beneath it first")
    {
        config_space_builder builder = builder_with({}, {"server/port"});
        check_refused(builder.register_element(required_element("server", anchor::root())), {"'server' cannot be required"});
    }

    SECTION("the element and its child first")
    {
        config_space_builder builder = builder_with({element("server", anchor::root()), element("port", anchor::keyspace("server"))});
        check_refused(builder.register_element(required_element("server", anchor::root())), {"'server'"});
    }

    SECTION("the required element first, then an element")
    {
        config_space_builder builder = builder_with({required_element("server", anchor::root())});
        check_refused(builder.register_element(element("port", anchor::keyspace("server"))), {"'port'", "required element 'server'"});
    }
}

TEST_CASE("a path refused beneath a required element stays undeclared", "[schema][registration_order]")
{
    config_space_builder builder = builder_with({required_element("server", anchor::root())});
    check_refused(builder.register_schema("server/port"), {"'server/port'", "required element 'server'"});
    check_refused(builder.register_schema("server/auth/user"), {"'server/auth/user'", "required element 'server'"});
    CHECK(builder.schema_count() == 0);
    check_refused(builder.register_element(element("name", anchor::keyspace("server/auth"))), {"undefined keyspace 'server/auth'"});
    CHECK(builder.register_schema("servers/port"));
}

TEST_CASE("a primary key takes no child in either order", "[schema][registration_order]")
{
    const schema_element key       = primary_key_element("name", anchor::keyspace("server"));
    const std::string    under_key = "cannot be declared under primary key 'server/name': a container carries no value, so no instance could state its key";

    SECTION("the key first, then an element")
    {
        config_space_builder builder = builder_with_keyed_server();
        check_refused(builder.register_element(element("first", anchor::keyspace("server/name"))), {"schema element 'first' " + under_key});
    }

    SECTION("a key that is also required, then an element")
    {
        schema_element both          = key;
        both.required                = true;
        config_space_builder builder = builder_with({element("server", anchor::root()), both});
        check_refused(builder.register_element(element("first", anchor::keyspace("server/name"))), {under_key});
    }

    SECTION("a path beneath it first, then the key")
    {
        config_space_builder builder = builder_with({}, {"server/name/first"});
        check_refused(builder.register_element(key), {"'name' cannot be a primary key", "a path is already declared beneath it"});
    }

    SECTION("a key at the root, then an element")
    {
        config_space_builder builder = builder_with({primary_key_element("name", anchor::root())});
        check_refused(builder.register_element(element("first", anchor::keyspace("name"))), {"'first'", "primary key 'name'"});
    }
}

TEST_CASE("a path refused beneath a primary key stays undeclared", "[schema][registration_order]")
{
    config_space_builder builder = builder_with_keyed_server();
    check_refused(builder.register_schema("server/name/first"), {"schema path 'server/name/first' cannot be declared under primary key 'server/name'"});
    check_refused(builder.register_schema("server/name/a/b"), {"schema path 'server/name/a/b' cannot be declared under primary key 'server/name'"});
    CHECK(builder.schema_count() == 0);
    check_refused(builder.register_element(element("port", anchor::keyspace("server/name/a"))), {"undefined keyspace 'server/name/a'"});
}

TEST_CASE("a builder that refused a child beneath a primary key stays usable", "[schema][registration_order]")
{
    config_space_builder builder = builder_with_keyed_server();
    CHECK_FALSE(builder.register_element(element("first", anchor::keyspace("server/name"))));
    CHECK(builder.register_element(element("port", anchor::keyspace("server"))));
    CHECK(builder.register_schema("server/names/first"));
    const config_space space = builder_result_test::built(builder);
    CHECK(known_failing::outcome(known_failing::load_values(space, {{"server/a/name", "a"}, {"server/a/port", "1"}})) == "loaded server/name=a server/port=1");
}

TEST_CASE("a bound larger than the member count is refused", "[schema][registration_order]")
{
    const std::vector<std::string> named{"'cache_policy' requires 4 active members but declares 3"};
    check_refused(register_bound(&exclusion_group::exactly, 4), named);
    check_refused(register_bound(&exclusion_group::at_least, 4), named);
    CHECK(register_bound(&exclusion_group::exactly, 3));
    CHECK(register_bound(&exclusion_group::at_least, 3));
    CHECK(register_bound(&exclusion_group::at_least, 0));
    CHECK(register_bound(&exclusion_group::at_most, 4));
}

TEST_CASE("a choice counts its options, not the members of its bundles", "[schema][registration_order]")
{
    config_space_builder builder = builder_with({element("cert", anchor::root()), element("key", anchor::root()), element("token", anchor::root())});
    const auto           mode    = [](std::size_t count)
    { return choice("auth_mode", anchor::root()).option(all_of({"cert", "key"})).option(all_of({"token"})).exactly(count); };
    check_refused(builder.register_constraint_group(mode(3)), {"'auth_mode' requires 3 active members but declares 2"});
    CHECK(builder.register_constraint_group(mode(2)));
}

TEST_CASE("the bound of a validator group is not measured", "[schema][registration_order]")
{
    config_space_builder builder;
    constraint_group     group = validate_group("always", anchor::root(), [](const config_node &) -> expected<void, std::string>
                                                { return {}; });
    group.bound                = group_bound::exactly;
    CHECK(builder.register_constraint_group(std::move(group)));
}
