#include "support/builder_result_test_support.h"

#include "nucleus/resolve/reference_resolution.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/tokenizer/tokenizer.h"
#include "nucleus/tokenizer/resolve_error.h"
#include "nucleus/tokenizer/substitution_budget.h"
#include "nucleus/tokenizer/tree_tokenizer_registry.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>

using namespace nucleus;

namespace {

const anchor server = anchor::keyspace("cluster/server");
const anchor auth   = anchor::keyspace("cluster/server/auth");

const std::string unique_auth_message    = "schema element 'user' cannot be declared under unique element 'cluster/server/auth': a container carries no "
                                           "value, so 'unique' on it can never compare a value";
const std::string undefined_user_message = "schema element 'first' cannot attach under undefined keyspace 'cluster/server/auth/user'";

token_result resolved_at(const std::string &leaf)
{
    keyspace building;
    building.set(key_path::parse("server/host").value(), value::owned("h"));
    building.set(key_path::parse("server/user").value(), value::owned("${rel:host}"));
    const tree_tokenizer_registry tree_tokenizer;
    substitution_budget           budget(default_expansion_budget, default_expansion_byte_budget);
    reference_resolution          references(building, tree_tokenizer, budget);
    return references.resolved(key_path::parse(leaf).value(), std::size_t{1} << 20, [](const key_path &) {});
}

void check_refused(const registration_result &result, const std::string &message)
{
    REQUIRE_FALSE(result);
    CHECK(result.error().code == errc::rejected_registration);
    CHECK(result.error().message == message);
}

config_space_builder keyed_cluster()
{
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server)})
        REQUIRE(builder.register_element(each));
    return builder;
}

void check_usable(config_space_builder &builder)
{
    CHECK(builder.register_element(element("port", server)));
    builder_result_test::built(builder);
}

}

TEST_CASE("resolving one leaf reports a leaf without a value instead of throwing", "[schema][unique][reference]")
{
    const token_result absent = resolved_at("server/port");
    REQUIRE_FALSE(absent);
    CHECK(absent.error().code == resolve_errc::missing_field);
    CHECK(absent.error().message == "no value at 'server/port'");

    const token_result literal = resolved_at("server/host");
    REQUIRE(literal);
    CHECK(literal.value() == "h");

    const token_result referred = resolved_at("server/user");
    REQUIRE(referred);
    CHECK(referred.value() == "h");
}

TEST_CASE("an element beneath a unique element is refused, and the builder stays usable", "[schema][unique][registration_order]")
{
    config_space_builder builder = keyed_cluster();
    REQUIRE(builder.register_element(unique_element("auth", server)));
    check_refused(builder.register_element(element("user", auth)), unique_auth_message);
    check_refused(builder.register_element(element("first", anchor::keyspace("cluster/server/auth/user"))), undefined_user_message);
    check_usable(builder);
}

TEST_CASE("a unique element over a declared path is refused, and the builder stays usable", "[schema][unique][registration_order]")
{
    config_space_builder builder = keyed_cluster();
    REQUIRE(builder.register_schema("cluster/server/auth/user"));
    check_refused(builder.register_element(unique_element("auth", server)),
                  "schema element 'auth' cannot be unique: a path is already declared beneath it, and a container carries no value");
    CHECK(builder.register_element(element("auth", server)));
    check_usable(builder);
}

TEST_CASE("a path beneath a unique element is refused, and the builder stays usable", "[schema][unique][registration_order]")
{
    config_space_builder builder = keyed_cluster();
    REQUIRE(builder.register_element(unique_element("auth", server)));
    check_refused(builder.register_schema("cluster/server/auth/user"),
                  "schema path 'cluster/server/auth/user' cannot be declared under unique element 'cluster/server/auth': a container carries "
                  "no value, so 'unique' on it can never compare a value");
    CHECK(builder.schema_count() == 0);
    check_refused(builder.register_element(element("first", anchor::keyspace("cluster/server/auth/user"))), undefined_user_message);
    check_usable(builder);
}

TEST_CASE("a unique element beneath a plain container still registers", "[schema][unique][registration_order]")
{
    config_space_builder builder = keyed_cluster();
    REQUIRE(builder.register_element(element("auth", server)));
    CHECK(builder.register_element(unique_element("user", auth)));
    check_usable(builder);
}
