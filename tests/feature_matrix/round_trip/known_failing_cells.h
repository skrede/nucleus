#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_ROUND_TRIP_KNOWN_FAILING_CELLS_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_ROUND_TRIP_KNOWN_FAILING_CELLS_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/mechanism.h"

#include "feature_matrix/conservation/known_failing_cells.h"

#include "feature_matrix/single_layer/known_failing_cells.h"

#include <array>

namespace nucleus::feature_matrix {

// The keyed merge left the repeated leaf without the ordinals the schema-aware emitter asks for.
inline constexpr mechanism xml_refuses_a_leaf_stored_without_ordinals{
        [](const cell &at)
        { return at.artifact == artifact_kind::xml && keyed_route_repeats_a_leaf_without_ordinals(at); },
        outcome::refused_emit, reason_fragments{"route/hop' lacks a concrete ordinal"}};

// The recognizer knows the ordinals of containers only. A leaf stored without ordinals replays, short of the values
// the merge lost.
inline constexpr mechanism argv_flag_indexes_a_repeated_leaf{
        [](const cell &at)
        {
            return at.artifact == artifact_kind::argv && at.leaf == leaf_shape::repeated_leaf &&
                    !keyed_route_repeats_a_leaf_without_ordinals(at);
        },
        outcome::refused_reload, reason_fragments{"/hop/0'"}};

// The artifact restates the name of the selected strain, and no layer above the documents may write that field.
inline constexpr mechanism argv_restates_the_strain_name{
        [](const cell &at)
        { return at.artifact == artifact_kind::argv && strained(at); },
        outcome::refused_reload, reason_fragments{"identity field 'cluster/server/name' is read-only"}};

inline constexpr std::array round_trip_mechanisms{
        identity_group_at_the_root,
        anonymous_server_loses_the_ordinals_of_a_container,
        anonymous_server_loses_the_ordinals_of_a_hop,
        keyed_merge_drops_the_ordinals_of_a_leaf,
        flat_grouping_splits_a_repeated_leaf,
        xml_refuses_a_leaf_stored_without_ordinals,
        argv_flag_indexes_a_repeated_leaf,
        argv_restates_the_strain_name};

inline bool known_failing_round_trip(const cell &at)
{
    return listed_in(round_trip_mechanisms, at);
}

}

#endif
