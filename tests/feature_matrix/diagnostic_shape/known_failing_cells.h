#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_DIAGNOSTIC_SHAPE_KNOWN_FAILING_CELLS_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_DIAGNOSTIC_SHAPE_KNOWN_FAILING_CELLS_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"

#include "feature_matrix/conservation/known_failing_cells.h"

namespace nucleus::feature_matrix {

// The schema gate quotes a refused value unescaped, and no axis changes that.
inline bool known_failing_diagnostic_shape(const cell &)
{
    return true;
}

inline outcome expected_diagnostic_shape_failure(const cell &at)
{
    return identity_group_at_the_root(at) ? outcome::refused_schema : outcome::violated;
}

}

#endif
