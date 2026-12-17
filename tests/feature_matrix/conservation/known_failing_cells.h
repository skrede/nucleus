#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_CONSERVATION_KNOWN_FAILING_CELLS_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_CONSERVATION_KNOWN_FAILING_CELLS_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/mechanism.h"

#include <array>

namespace nucleus::feature_matrix {

inline constexpr mechanism identity_group_at_the_root{
        [](const cell &at)
        { return keyed(at) && at.place == anchor_place::root; },
        outcome::refused_schema, reason_fragments{"has no declared identifier field 'id'"}};

// The second value of a repeated leaf is taken for the start of the next instance.
inline constexpr mechanism flat_grouping_splits_a_repeated_leaf{
        [](const cell &at)
        { return keyed(at) && at.leaf == leaf_shape::repeated_leaf && at.overlay == overlay_kind::unindexed; },
        outcome::refused_load, reason_fragments{"field 'hop' repeated"}};

// Without ordinals a keyed merge takes the values of a repeated leaf for rewrites of one leaf.
inline bool keyed_route_repeats_a_leaf_without_ordinals(const cell &at)
{
    return keyed(at) && at.leaf == leaf_shape::repeated_leaf && !writes_resolved_paths(at);
}

inline constexpr reason_fragments a_repeated_leaf_holds_only_its_last_value{"differs in hop from hop[1], hop[0], hop[1]:"};

inline constexpr mechanism keyed_merge_collapses_a_repeated_leaf{
        keyed_route_repeats_a_leaf_without_ordinals, outcome::violated, a_repeated_leaf_holds_only_its_last_value};

inline constexpr std::array conservation_mechanisms{
        identity_group_at_the_root,
        flat_grouping_splits_a_repeated_leaf,
        keyed_merge_collapses_a_repeated_leaf};

inline bool known_failing_conservation(const cell &at)
{
    return listed_in(conservation_mechanisms, at);
}

}

#endif
