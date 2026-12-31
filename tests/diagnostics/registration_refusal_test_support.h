#ifndef HPP_GUARD_NUCLEUS_TESTS_DIAGNOSTICS_REGISTRATION_REFUSAL_TEST_SUPPORT_H
#define HPP_GUARD_NUCLEUS_TESTS_DIAGNOSTICS_REGISTRATION_REFUSAL_TEST_SUPPORT_H

#include "support/escaped_echo_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

namespace nucleus::message_test {

using escaped_echo_test::registration_refusal;

inline config_space_builder builder_with(const std::vector<schema_element> &elements)
{
    config_space_builder builder;
    for(const schema_element &declared : elements)
        REQUIRE(builder.register_element(declared));
    return builder;
}

inline std::string element_refusal(const std::vector<schema_element> &accepted, const schema_element &refused)
{
    config_space_builder builder = builder_with(accepted);
    return registration_refusal(builder.register_element(refused));
}

inline std::string build_refusal(config_space_builder builder)
{
    const auto built = builder.build();
    REQUIRE_FALSE(built);
    REQUIRE(built.error().code == errc::rejected_registration);
    return built.error().message;
}

}

#endif
