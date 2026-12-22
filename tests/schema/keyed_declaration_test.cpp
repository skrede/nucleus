#include "known_failing/keyed/keyed_test_support.h"

#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using flat_fields = std::vector<std::pair<std::string, std::string>>;

std::string needs_repeated(const std::string &path)
{
    return "element '" + path + "' declares a keyed merge mode but does not repeat: a keyed merge mode needs a repeated element";
}

std::string nested_in_keyed(const std::string &inner, const std::string &outer)
{
    return "element '" + inner + "' declares a keyed merge mode inside keyed collection '" + outer + "', whose merge already decides it";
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

config_space_builder nested_builder(merge_mode outer, merge_mode inner, const std::string &parent)
{
    config_space_builder builder = output_builder(outer, {output_field("via"), merging(repeated_element("s", anchor::keyspace(parent)), inner), element("k", anchor::keyspace(parent + "/s"))});
    key_by_name(builder);
    REQUIRE(builder.register_identity_group(identity_group("keys", anchor::keyspace(parent)).members({"s"}).field("k")));
    return builder;
}

config_space_builder sibling_builder(merge_mode mode)
{
    config_space_builder builder = output_builder(mode, {});
    REQUIRE(builder.register_element(merging(repeated_element("outputs", anchor::keyspace("endpoints")), mode)));
    REQUIRE(builder.register_element(element("name", anchor::keyspace("endpoints/outputs"))));
    key_by_name(builder);
    REQUIRE(builder.register_identity_group(identity_group("others", anchor::keyspace("endpoints")).members({"outputs"}).field("name")));
    return builder;
}

void check_refused(config_space_builder &builder, const std::string &message)
{
    const expected<config_space, error> refused = builder.build();
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().code == errc::rejected_registration);
    CHECK(refused.error().message == message);
}

std::string build_outcome(config_space_builder &builder, const flat_fields &fields)
{
    const expected<config_space, error> space = builder.build();
    if(!space)
        return "refused: " + space.error().message;
    return "built, then " + outcome(load_values(*space, fields));
}

}

TEST_CASE("a keyed merge mode on an element that does not repeat fails the build", "[schema][keyed]")
{
    for(const merge_mode mode : {merge_mode::unite, merge_mode::replace_by_key})
    {
        config_space_builder endpoints = endpoints_builder(merging(element("endpoints", anchor::root()), mode));
        check_refused(endpoints, needs_repeated("endpoints"));
        check_refused(endpoints, needs_repeated("endpoints"));
        config_space_builder servers = server_builder(mode);
        check_refused(servers, needs_repeated("cluster/server"));
    }
}

TEST_CASE("an element that does not repeat builds without a keyed merge mode", "[schema][keyed]")
{
    const flat_fields    port{{"endpoints/port", "1"}};
    config_space_builder plain = endpoints_builder(element("endpoints", anchor::root()));
    CHECK(build_outcome(plain, port) == "built, then loaded endpoints/port=1");
    config_space_builder ordinal = endpoints_builder(merging(element("endpoints", anchor::root()), merge_mode::replace_by_ordinal));
    CHECK(build_outcome(ordinal, port) == "built, then loaded endpoints/port=1");
}

TEST_CASE("a keyed merge mode inside a keyed collection fails the build", "[schema][keyed]")
{
    for(const merge_mode outer : {merge_mode::unite, merge_mode::replace_by_key})
        for(const merge_mode inner : {merge_mode::unite, merge_mode::replace_by_key})
        {
            config_space_builder direct = nested_builder(outer, inner, "endpoints/output");
            check_refused(direct, nested_in_keyed("endpoints/output/s", "endpoints/output"));
            check_refused(direct, nested_in_keyed("endpoints/output/s", "endpoints/output"));
            config_space_builder deeper = nested_builder(outer, inner, "endpoints/output/via");
            check_refused(deeper, nested_in_keyed("endpoints/output/via/s", "endpoints/output"));
        }
}

TEST_CASE("a keyed collection builds inside an ordinal collection, beside another, and around an ordinal one", "[schema][keyed]")
{
    const flat_fields inner{{"endpoints/output/name", "a"}, {"endpoints/output/s[0]/k", "1"}};
    for(const merge_mode mode : {merge_mode::unite, merge_mode::replace_by_key})
    {
        config_space_builder ordinal = nested_builder(mode, merge_mode::replace_by_ordinal, "endpoints/output");
        CHECK(build_outcome(ordinal, inner) == "built, then loaded endpoints/output[0]/name=a endpoints/output[0]/s[0]/k=1");
        config_space_builder outer_ordinal = nested_builder(merge_mode::replace_by_ordinal, mode, "endpoints/output");
        CHECK(build_outcome(outer_ordinal, {{"endpoints/output[0]/name", "a"}, {"endpoints/output[0]/s/k", "1"}}) ==
              "built, then loaded endpoints/output[0]/name=a endpoints/output[0]/s[0]/k=1");
        config_space_builder siblings = sibling_builder(mode);
        CHECK(build_outcome(siblings, {{"endpoints/output/name", "a"}, {"endpoints/outputs/name", "b"}}) ==
              "built, then loaded endpoints/output[0]/name=a endpoints/outputs[0]/name=b");
    }
}
