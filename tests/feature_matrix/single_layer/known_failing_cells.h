#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SINGLE_LAYER_KNOWN_FAILING_CELLS_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SINGLE_LAYER_KNOWN_FAILING_CELLS_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"

#include "feature_matrix/conservation/known_failing_cells.h"

namespace nucleus::feature_matrix {

// A keyed merge stores the document's repeated leaf without ordinals, which clashes with the overlay's indexed one.
inline bool keyed_merge_drops_the_ordinals_of_a_leaf(const cell &at)
{
    return keyed(at) && at.leaf == leaf_shape::repeated_leaf && at.overlay == overlay_kind::indexed;
}

// The second value of a repeated leaf is taken for the start of the next instance.
inline bool flat_grouping_splits_a_repeated_leaf(const cell &at)
{
    return keyed(at) && at.leaf == leaf_shape::repeated_leaf && at.overlay == overlay_kind::unindexed;
}

inline bool nested_keyed_collection_outlives_its_instance(const cell &at)
{
    return keyed(at) && at.place == anchor_place::under_repeated && at.overlay == overlay_kind::whole;
}

// Under the file-level policy that reaches keyed routes outside the strain's container too.
inline bool keyed_collection_ignores_the_strain_scope(const cell &at)
{
    return strained(at) && keyed(at) && (at.place != anchor_place::root || at.strain == strain_kind::file_level);
}

// The nested-only overlay is the one that supplies an ordinal instance in part, which makes the merge visible.
inline bool strain_merges_an_ordinal_instance_by_field(const cell &at)
{
    return strained(at) && !keyed(at) && at.overlay == overlay_kind::nested_only;
}

inline bool refuses_to_load(const cell &at)
{
    return anonymous_server_loses_ordinals(at) || keyed_merge_drops_the_ordinals_of_a_leaf(at) ||
            flat_grouping_splits_a_repeated_leaf(at);
}

inline bool known_failing_single_layer(const cell &at)
{
    const bool scope_shows_in_an_instance = at.place == anchor_place::under_repeated && keyed_collection_ignores_the_strain_scope(at);
    return identity_group_at_the_root(at) || refuses_to_load(at) || nested_keyed_collection_outlives_its_instance(at) ||
            scope_shows_in_an_instance || strain_merges_an_ordinal_instance_by_field(at);
}

inline outcome expected_single_layer_failure(const cell &at)
{
    if(identity_group_at_the_root(at))
        return outcome::refused_schema;
    return refuses_to_load(at) ? outcome::refused_load : outcome::violated;
}

}

#endif
