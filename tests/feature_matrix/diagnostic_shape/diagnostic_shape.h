#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_DIAGNOSTIC_SHAPE_DIAGNOSTIC_SHAPE_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_DIAGNOSTIC_SHAPE_DIAGNOSTIC_SHAPE_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/schema_factory.h"
#include "feature_matrix/overlay_factory.h"
#include "feature_matrix/document_factory.h"

#include "feature_matrix/typo_rejection/typo_rejection.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include <string>
#include <cstdint>
#include <utility>
#include <algorithm>
#include <string_view>

namespace nucleus::feature_matrix {

inline constexpr std::string_view forging_level = "wrong\x1b[2J\n  - forged";

inline bool ascii_control(char byte)
{
    const auto code = static_cast<std::uint8_t>(byte);
    return code < 0x20 || code == 0x7f;
}

// docs/constraint-groups.md: every reason is appended "as `\n  - <reason>`", and one wrong value is one reason.
inline verdict shape_of_one_reason(const std::string &message)
{
    const auto newlines = std::ranges::count(message, '\n');
    const auto controls = std::ranges::count_if(message, ascii_control) - newlines;
    if(newlines == 1 && controls == 0)
        return holds();
    return violated(std::to_string(newlines) + " newlines and " + std::to_string(controls) + " other control bytes: " + message);
}

inline verdict reports_a_level_on_one_line(const cell &at, std::string_view level)
{
    const expected<config_space, error> space = space_of(at);
    if(!space)
        return refused(outcome::refused_schema, space.error());
    entries supplied = flat_entries(at);
    supplied.emplace_back(route_path(at, 0) + "/level", level);
    const load_result loaded = load_flat(*space, with_strain(at, std::move(supplied)));
    if(loaded)
        return violated("the level was accepted");
    if(loaded.error().code != errc::schema_violation)
        return refused(outcome::refused_load, loaded.error());
    return shape_of_one_reason(loaded.error().message);
}

}

#endif
