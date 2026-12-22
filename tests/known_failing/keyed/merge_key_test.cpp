#include "known_failing/keyed/keyed_test_support.h"

#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

std::string build_outcome(config_space_builder builder)
{
    const expected<config_space, error> space = builder.build();
    if(!space)
        return "build refused";
    return "built, then " + outcome(load_values(*space, {{"endpoints/output[0]/name", "a"}}));
}

}

TEST_CASE("a keyed merge mode without an identity group fails the build", "[keyed]")
{
    for(const merge_mode mode : {merge_mode::unite, merge_mode::replace_by_key})
    {
        config_space_builder                builder = output_builder(mode, {});
        const expected<config_space, error> refused = builder.build();
        REQUIRE_FALSE(refused.has_value());
        REQUIRE(refused.error().code == errc::rejected_registration);
        REQUIRE(refused.error().message == "repeated element 'endpoints/output' declares a keyed merge mode but no identity group provides its merge key");
        key_by_name(builder);
        REQUIRE(build_outcome(std::move(builder)) == "built, then loaded endpoints/output[0]/name=a");
    }
}

TEST_CASE("a keyed merge mode with an identity group and an ordinal mode without one build", "[keyed]")
{
    for(const merge_mode mode : {merge_mode::unite, merge_mode::replace_by_key})
    {
        config_space_builder builder = output_builder(mode, {});
        key_by_name(builder);
        REQUIRE(build_outcome(std::move(builder)) == "built, then loaded endpoints/output[0]/name=a");
    }
    REQUIRE(build_outcome(output_builder(merge_mode::replace_by_ordinal, {})) == "built, then loaded endpoints/output[0]/name=a");
}
