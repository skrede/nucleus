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

#include "nucleus/utility/display_controls.h"

#include <string>
#include <cstddef>
#include <utility>
#include <algorithm>
#include <string_view>

namespace nucleus::feature_matrix {

// Clears the terminal, adds a line in the form of a reason, and ends in a delete, a C1 control and a bidi override.
inline constexpr std::string_view forging_level = "wrong\x1b[2J\n  - forged\x7f\xc2\x9b\xe2\x80\xae";

inline std::size_t display_controls_in(std::string_view text)
{
    std::size_t count = 0;
    while(!text.empty())
    {
        const std::string_view sequence = nucleus::detail::display_sequence(text);
        if(nucleus::detail::is_display_control(sequence))
            ++count;
        text.remove_prefix(sequence.size());
    }
    return count;
}

// docs/constraint-groups.md: every reason is appended "as `\n  - <reason>`", and one wrong value is one reason.
inline verdict shape_of_one_reason(const std::string &message, std::string_view quoted)
{
    const auto        newlines = static_cast<std::size_t>(std::ranges::count(message, '\n'));
    const std::size_t controls = display_controls_in(message) - newlines;
    const bool        shown    = message.find(nucleus::detail::displayed_text(quoted)) != std::string::npos;
    if(newlines == 1 && controls == 0 && shown)
        return holds();
    return violated(std::to_string(newlines) + " newlines, " + std::to_string(controls) + " other controls, value " +
                    (shown ? "shown: " : "not shown: ") + message);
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
    return shape_of_one_reason(loaded.error().message, level);
}

}

#endif
