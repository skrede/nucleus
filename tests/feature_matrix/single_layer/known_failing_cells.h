#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SINGLE_LAYER_KNOWN_FAILING_CELLS_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SINGLE_LAYER_KNOWN_FAILING_CELLS_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/mechanism.h"

#include "feature_matrix/conservation/known_failing_cells.h"

#include <array>

namespace nucleus::feature_matrix {

// A keyed merge stores the document's repeated leaf without ordinals, which clashes with the overlay's indexed one.
inline constexpr mechanism keyed_merge_drops_the_ordinals_of_a_leaf{
        [](const cell &at)
        { return keyed(at) && at.leaf == leaf_shape::repeated_leaf && at.overlay == overlay_kind::indexed; },
        outcome::refused_load, "must use one indexed storage shape"};

inline constexpr mechanism nested_keyed_collection_outlives_its_instance{
        [](const cell &at)
        { return keyed(at) && at.place == anchor_place::under_repeated && at.overlay == overlay_kind::whole; },
        outcome::violated, "1 mixed: path:base.xml + stack[0] in "};

// Under the file-level policy that reaches keyed routes outside the strain's container too.
inline bool keyed_collection_ignores_the_strain_scope(const cell &at)
{
    return strained(at) && keyed(at) && (at.place != anchor_place::root || at.strain == strain_kind::file_level);
}

inline constexpr mechanism ignored_strain_scope_mixes_an_instance{
        [](const cell &at)
        { return at.place == anchor_place::under_repeated && keyed_collection_ignores_the_strain_scope(at); },
        outcome::violated, "1 mixed: path:base.xml + path:derived.xml in "};

// The nested-only overlay is the one that supplies an ordinal instance in part, which makes the merge visible.
inline constexpr mechanism strain_merges_an_ordinal_instance_by_field{
        [](const cell &at)
        { return strained(at) && !keyed(at) && at.overlay == overlay_kind::nested_only; },
        outcome::violated, "1 mixed: path:base.xml + stack[0] in "};

inline constexpr std::array single_layer_mechanisms{
        identity_group_at_the_root,
        anonymous_server_loses_the_ordinals_of_a_container,
        anonymous_server_loses_the_ordinals_of_a_hop,
        keyed_merge_drops_the_ordinals_of_a_leaf,
        flat_grouping_splits_a_repeated_leaf,
        nested_keyed_collection_outlives_its_instance,
        ignored_strain_scope_mixes_an_instance,
        strain_merges_an_ordinal_instance_by_field};

inline bool known_failing_single_layer(const cell &at)
{
    return listed_in(single_layer_mechanisms, at);
}

}

#endif
