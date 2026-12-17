#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_TYPO_REJECTION_KNOWN_FAILING_CELLS_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_TYPO_REJECTION_KNOWN_FAILING_CELLS_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/mechanism.h"

#include "feature_matrix/conservation/known_failing_cells.h"

#include <array>

namespace nucleus::feature_matrix {

// An undeclared segment directly beneath the key outlives the key, and the gate then reads it as the key of a declared
// path. The content loads beneath that segment.
inline constexpr mechanism strain_key_hides_an_undeclared_segment{
        strained, outcome::violated, reason_fragments{"only directly beneath the strain key:"}};

inline constexpr std::array typo_rejection_mechanisms{identity_group_at_the_root, strain_key_hides_an_undeclared_segment};

inline bool known_failing_typo_rejection(const cell &at)
{
    return listed_in(typo_rejection_mechanisms, at);
}

}

#endif
