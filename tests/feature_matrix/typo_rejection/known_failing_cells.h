#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_TYPO_REJECTION_KNOWN_FAILING_CELLS_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_TYPO_REJECTION_KNOWN_FAILING_CELLS_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"

#include "feature_matrix/conservation/known_failing_cells.h"

namespace nucleus::feature_matrix {

// An undeclared segment directly beneath the key is dropped, and what follows it lands on the declared path.
inline bool strain_key_hides_an_undeclared_segment(const cell &at)
{
    return strained(at);
}

inline bool known_failing_typo_rejection(const cell &at)
{
    return identity_group_at_the_root(at) || strain_key_hides_an_undeclared_segment(at);
}

inline outcome expected_typo_rejection_failure(const cell &at)
{
    return identity_group_at_the_root(at) ? outcome::refused_schema : outcome::violated;
}

}

#endif
