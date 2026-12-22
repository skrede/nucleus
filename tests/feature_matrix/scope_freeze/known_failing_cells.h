#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SCOPE_FREEZE_KNOWN_FAILING_CELLS_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SCOPE_FREEZE_KNOWN_FAILING_CELLS_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/mechanism.h"

#include "feature_matrix/single_layer/known_failing_cells.h"

#include <array>

namespace nucleus::feature_matrix {

// An overlay that gives the enclosing node whole replaces the routes the policy should have kept out.
inline constexpr mechanism ignored_strain_scope_admits_routes{
        [](const cell &at)
        { return keyed_collection_ignores_the_strain_scope(at) && !(at.place == anchor_place::under_repeated && whole_instances(at)); },
        outcome::violated, reason_fragments{"the second document gave only routes:"}};

inline constexpr std::array scope_freeze_mechanisms{
        ignored_strain_scope_admits_routes};

inline bool known_failing_scope_freeze(const cell &at)
{
    return listed_in(scope_freeze_mechanisms, at);
}

}

#endif
