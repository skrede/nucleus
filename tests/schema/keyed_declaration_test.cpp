#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

std::string needs_repeated(const std::string &path)
{
    return "element '" + path + "' declares a keyed merge mode but does not repeat: a keyed merge mode needs a repeated element";
}

config_space_builder endpoints_builder(const schema_element &endpoints)
{
    config_space_builder builder;
    REQUIRE(builder.register_element(endpoints));
    REQUIRE(builder.register_element(element("port", anchor::keyspace("endpoints"))));
    return builder;
}

config_space_builder server_builder(merge_mode mode)
{
    config_space_builder builder;
    REQUIRE(builder.register_element(element("cluster", anchor::root())));
    REQUIRE(builder.register_element(merging(element("server", anchor::keyspace("cluster")), mode)));
    REQUIRE(builder.register_element(element("name", anchor::keyspace("cluster/server"))));
    REQUIRE(builder.register_identity_group(identity_group("servers", anchor::keyspace("cluster")).members({"server"}).field("name")));
    return builder;
}

void check_refused(config_space_builder &builder, const std::string &path)
{
    const expected<config_space, error> refused = builder.build();
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == errc::rejected_registration);
    CHECK(refused.error().message == needs_repeated(path));
}

std::string build_outcome(config_space_builder &builder)
{
    const expected<config_space, error> space = builder.build();
    if(!space)
        return "refused: " + space.error().message;
    return "built, then " + outcome(load_values(*space, {{"endpoints/port", "1"}}));
}

}

TEST_CASE("a keyed merge mode on an element that does not repeat fails the build", "[schema][keyed]")
{
    for(const merge_mode mode : {merge_mode::unite, merge_mode::replace_by_key})
    {
        config_space_builder endpoints = endpoints_builder(merging(element("endpoints", anchor::root()), mode));
        check_refused(endpoints, "endpoints");
        check_refused(endpoints, "endpoints");
        config_space_builder servers = server_builder(mode);
        check_refused(servers, "cluster/server");
    }
}

TEST_CASE("an element that does not repeat builds without a keyed merge mode", "[schema][keyed]")
{
    config_space_builder plain = endpoints_builder(element("endpoints", anchor::root()));
    CHECK(build_outcome(plain) == "built, then loaded endpoints/port=1");
    config_space_builder ordinal = endpoints_builder(merging(element("endpoints", anchor::root()), merge_mode::replace_by_ordinal));
    CHECK(build_outcome(ordinal) == "built, then loaded endpoints/port=1");
}
