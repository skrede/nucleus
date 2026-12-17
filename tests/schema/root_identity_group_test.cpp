#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

identity_group_spec names_at_the_root()
{
    return identity_group("names", anchor::root()).members({"output"}).field("name");
}

config_space space_with_outputs(schema_element output)
{
    config_space_builder builder;
    REQUIRE(builder.register_element(std::move(output)));
    REQUIRE(builder.register_element(element("name", anchor::keyspace("output"))));
    REQUIRE(builder.register_element(element("port", anchor::keyspace("output"))));
    const registration_result group = builder.register_identity_group(names_at_the_root());
    INFO((group ? std::string{} : group.error().message));
    REQUIRE(group);
    REQUIRE(builder.register_element(keyref_element("target", anchor::root(), "names")));
    return builder_result_test::built(builder);
}

config_space space_with_united_outputs()
{
    return space_with_outputs(merging(repeated_element("output", anchor::root()), merge_mode::unite));
}

}

TEST_CASE("a collection at the root merges by the key of its identity group", "[schema][root_identity_group]")
{
    runtime_source    lower({{"output[0]/name", "a"}, {"output[0]/port", "1"}});
    runtime_source    upper({{"output[0]/name", "b"}, {"output[0]/port", "2"}});
    const load_result result = load_config(space_with_united_outputs(), source_stack{std::move(lower), std::move(upper)});
    REQUIRE(outcome(result) == "loaded output[0]/name=a output[0]/port=1 output[1]/name=b output[1]/port=2");
}

TEST_CASE("a keyref resolves against an identity group at the root", "[schema][root_identity_group]")
{
    const config_space space = space_with_united_outputs();

    SECTION("a known name loads")
    {
        REQUIRE(outcome(load_values(space, {{"output[0]/name", "a"}, {"target", "a"}})) == "loaded output[0]/name=a target=a");
    }

    SECTION("an unknown name is refused")
    {
        const load_result result = load_values(space, {{"output[0]/name", "a"}, {"target", "z"}});
        REQUIRE_FALSE(result);
        CHECK(result.error().code == errc::schema_violation);
        CHECK(result.error().message.find("'z'") != std::string::npos);
        CHECK(result.error().message.find("'names'") != std::string::npos);
    }
}

TEST_CASE("a duplicate identifier in an identity group at the root is refused", "[schema][root_identity_group]")
{
    const config_space space  = space_with_outputs(repeated_element("output", anchor::root()));
    const load_result  result = load_values(space, {{"output[0]/name", "a"}, {"output[1]/name", "a"}});
    REQUIRE_FALSE(result);
    CHECK(result.error().code == errc::schema_violation);
    CHECK(result.error().message.find("'a'") != std::string::npos);
    CHECK(result.error().message.find("not unique") != std::string::npos);
}

TEST_CASE("a member at the root without its identifier field is refused", "[schema][root_identity_group]")
{
    config_space_builder builder;
    REQUIRE(builder.register_element(repeated_element("output", anchor::root())));
    const registration_result group = builder.register_identity_group(names_at_the_root());
    REQUIRE_FALSE(group);
    CHECK(group.error().code == errc::rejected_registration);
    CHECK(group.error().message == "identity group 'names' member 'output' has no declared identifier field 'name'");
}
