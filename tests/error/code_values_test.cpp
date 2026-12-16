#include "nucleus/error.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>

using nucleus::errc;

// The codes and values released in 0.4.2. A host may store or compare the number, so a new code is
// appended after the last one and no released code moves.
static_assert(static_cast<std::int32_t>(errc::unreadable_source) == 0,
              "the value of unreadable_source is part of the public contract");
static_assert(static_cast<std::int32_t>(errc::malformed_source) == 1,
              "the value of malformed_source is part of the public contract");
static_assert(static_cast<std::int32_t>(errc::unwritable_destination) == 2,
              "the value of unwritable_destination is part of the public contract");
static_assert(static_cast<std::int32_t>(errc::invalid_inheritance) == 3,
              "the value of invalid_inheritance is part of the public contract");
static_assert(static_cast<std::int32_t>(errc::unmet_capability) == 4,
              "the value of unmet_capability is part of the public contract");
static_assert(static_cast<std::int32_t>(errc::layering_violation) == 5,
              "the value of layering_violation is part of the public contract");
static_assert(static_cast<std::int32_t>(errc::unresolved_token) == 6,
              "the value of unresolved_token is part of the public contract");
static_assert(static_cast<std::int32_t>(errc::invalid_selection) == 7,
              "the value of invalid_selection is part of the public contract");
static_assert(static_cast<std::int32_t>(errc::schema_violation) == 8,
              "the value of schema_violation is part of the public contract");
static_assert(static_cast<std::int32_t>(errc::failed_conversion) == 9,
              "the value of failed_conversion is part of the public contract");
static_assert(static_cast<std::int32_t>(errc::rejected_registration) == 10,
              "the value of rejected_registration is part of the public contract");
static_assert(static_cast<std::int32_t>(errc::sealed_builder) == 11,
              "the value of sealed_builder is part of the public contract");
static_assert(static_cast<std::int32_t>(errc::absent_key) == 12,
              "the value of absent_key is part of the public contract");
static_assert(static_cast<std::int32_t>(errc::index_required) == 13,
              "the value of index_required is part of the public contract");
static_assert(static_cast<std::int32_t>(errc::missing_converter) == 14,
              "the value of missing_converter is part of the public contract");
static_assert(static_cast<std::int32_t>(errc::mismatched_type) == 15,
              "the value of mismatched_type is part of the public contract");
static_assert(static_cast<std::int32_t>(errc::ambiguous_result) == 16,
              "the value of ambiguous_result is part of the public contract");

TEST_CASE("the first and the last released error code keep their values", "[error][values]")
{
    CHECK(static_cast<std::int32_t>(errc::unreadable_source) == 0);
    CHECK(static_cast<std::int32_t>(errc::ambiguous_result) == 16);
}
