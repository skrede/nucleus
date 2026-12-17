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

// A document loses every ordinal beneath it.
inline bool beneath_an_anonymous_server(const cell &at)
{
    return strained(at) && at.overlay == overlay_kind::whole && at.place != anchor_place::root;
}

// The identifier still places a keyed route, unless something else in its path repeats.
inline constexpr mechanism anonymous_server_loses_the_ordinals_of_a_container{
        [](const cell &at)
        { return beneath_an_anonymous_server(at) && (!keyed(at) || at.place == anchor_place::under_repeated); },
        outcome::refused_load, reason_fragments{"source 'stack[0]'", "repeated container 'cluster/server/", "without naming an instance"}};

inline constexpr mechanism anonymous_server_loses_the_ordinals_of_a_hop{
        [](const cell &at)
        { return beneath_an_anonymous_server(at) && keyed(at) && at.leaf != leaf_shape::scalar; },
        outcome::refused_load, reason_fragments{"field 'hop"}};

// The second value of a repeated leaf is taken for the start of the next instance.
inline constexpr mechanism flat_grouping_splits_a_repeated_leaf{
        [](const cell &at)
        { return keyed(at) && at.leaf == leaf_shape::repeated_leaf && at.overlay == overlay_kind::unindexed; },
        outcome::refused_load, reason_fragments{"field 'hop' repeated"}};

// Without ordinals a keyed merge takes the values of a repeated leaf for rewrites of one leaf.
inline bool keyed_route_repeats_a_leaf_without_ordinals(const cell &at)
{
    return keyed(at) && at.leaf == leaf_shape::repeated_leaf && at.overlay != overlay_kind::indexed;
}

inline constexpr reason_fragments a_repeated_leaf_holds_only_its_last_value{"differs in hop from hop[1], hop[0], hop[1]:"};

inline constexpr mechanism keyed_merge_collapses_a_repeated_leaf{
        keyed_route_repeats_a_leaf_without_ordinals, outcome::violated, a_repeated_leaf_holds_only_its_last_value};

inline constexpr std::array conservation_mechanisms{
        identity_group_at_the_root,
        anonymous_server_loses_the_ordinals_of_a_container,
        anonymous_server_loses_the_ordinals_of_a_hop,
        flat_grouping_splits_a_repeated_leaf,
        keyed_merge_collapses_a_repeated_leaf};

inline bool known_failing_conservation(const cell &at)
{
    return listed_in(conservation_mechanisms, at);
}

}

#endif
