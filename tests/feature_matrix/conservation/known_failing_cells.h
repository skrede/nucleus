#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_CONSERVATION_KNOWN_FAILING_CELLS_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_CONSERVATION_KNOWN_FAILING_CELLS_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"

namespace nucleus::feature_matrix {

inline bool identity_group_at_the_root(const cell &at)
{
    return keyed(at) && at.place == anchor_place::root;
}

// Beneath an anonymous server a document loses every ordinal. A keyed route survives that, because its identifier
// places it, unless something else in its path repeats.
inline bool anonymous_server_loses_ordinals(const cell &at)
{
    const bool placed_by_identifier = keyed(at) && at.place == anchor_place::nested && at.leaf == leaf_shape::scalar;
    return strained(at) && at.overlay == overlay_kind::whole && at.place != anchor_place::root && !placed_by_identifier;
}

// Without ordinals a keyed merge takes the values of a repeated leaf for rewrites of one leaf.
inline bool keyed_route_repeats_a_leaf_without_ordinals(const cell &at)
{
    return keyed(at) && at.leaf == leaf_shape::repeated_leaf && at.overlay != overlay_kind::indexed;
}

inline bool known_failing_conservation(const cell &at)
{
    return identity_group_at_the_root(at) || anonymous_server_loses_ordinals(at) || keyed_route_repeats_a_leaf_without_ordinals(at);
}

inline outcome expected_conservation_failure(const cell &at)
{
    if(identity_group_at_the_root(at))
        return outcome::refused_schema;
    if(anonymous_server_loses_ordinals(at) || at.overlay == overlay_kind::unindexed)
        return outcome::refused_load;
    return outcome::violated;
}

}

#endif
