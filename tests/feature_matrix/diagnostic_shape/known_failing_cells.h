#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_DIAGNOSTIC_SHAPE_KNOWN_FAILING_CELLS_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_DIAGNOSTIC_SHAPE_KNOWN_FAILING_CELLS_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/mechanism.h"

#include "feature_matrix/conservation/known_failing_cells.h"

#include <array>

namespace nucleus::feature_matrix {

// No axis changes how the gate quotes.
inline constexpr mechanism schema_gate_quotes_a_value_unescaped{
        [](const cell &)
        { return true; },
        outcome::violated, reason_fragments{"2 newlines, 4 other controls, value not shown:"}};

inline constexpr std::array diagnostic_shape_mechanisms{identity_group_at_the_root, schema_gate_quotes_a_value_unescaped};

inline bool known_failing_diagnostic_shape(const cell &at)
{
    return listed_in(diagnostic_shape_mechanisms, at);
}

}

#endif
