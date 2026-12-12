#include "nucleus/config_source/extension_registry.h"

#include "nucleus/error.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

TEST_CASE("an empty parser factory is refused when it claims an extension", "[extension]")
{
    nucleus::extension_registry registry;

    const nucleus::extension_result claimed = registry.claim({"cfg"}, nucleus::parser_factory{});
    REQUIRE_FALSE(claimed);
    CHECK(claimed.error().code == nucleus::errc::rejected_registration);
    CHECK(claimed.error().message.find("parser factory is empty") != std::string::npos);
    CHECK(registry.size() == 0);
    CHECK_FALSE(registry.claims("cfg"));
    CHECK_FALSE(registry.open("settings.cfg").has_value());
}
