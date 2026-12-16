#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_ROUND_TRIP_KNOWN_FAILING_CELLS_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_ROUND_TRIP_KNOWN_FAILING_CELLS_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"

#include "feature_matrix/conservation/known_failing_cells.h"

#include "feature_matrix/single_layer/known_failing_cells.h"

namespace nucleus::feature_matrix {

// The keyed merge left the repeated leaf without the ordinals the schema-aware emitter asks for.
inline bool xml_refuses_a_leaf_stored_without_ordinals(const cell &at)
{
    return at.artifact == artifact_kind::xml && keyed_route_repeats_a_leaf_without_ordinals(at);
}

// The artifact restates the name of the selected strain, and no layer above the documents may write that field.
inline bool argv_restates_the_strain_name(const cell &at)
{
    return at.artifact == artifact_kind::argv && strained(at);
}

// The recognizer knows the ordinals of containers only. A leaf stored without ordinals replays, short of the values
// the merge lost.
inline bool argv_flag_indexes_a_repeated_leaf(const cell &at)
{
    return at.artifact == artifact_kind::argv && at.leaf == leaf_shape::repeated_leaf &&
            !keyed_route_repeats_a_leaf_without_ordinals(at);
}

inline bool known_failing_round_trip(const cell &at)
{
    return identity_group_at_the_root(at) || refuses_to_load(at) || xml_refuses_a_leaf_stored_without_ordinals(at) ||
            argv_restates_the_strain_name(at) || argv_flag_indexes_a_repeated_leaf(at);
}

inline outcome expected_round_trip_failure(const cell &at)
{
    if(identity_group_at_the_root(at))
        return outcome::refused_schema;
    if(refuses_to_load(at))
        return outcome::refused_load;
    return at.artifact == artifact_kind::xml ? outcome::refused_emit : outcome::refused_reload;
}

}

#endif
