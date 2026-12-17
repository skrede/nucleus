#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SINGLE_LAYER_UNJUDGED_CELLS_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SINGLE_LAYER_UNJUDGED_CELLS_H

#include "feature_matrix/axes.h"

namespace nucleus::feature_matrix {

// A plain-ordinal flag patches what has loaded, so it is not one of these.
inline bool writes_single_keyed_routes(const cell &at)
{
    return keyed(at) &&
            (at.overlay == overlay_kind::indexed || at.overlay == overlay_kind::unindexed || at.overlay == overlay_kind::nested_only);
}

// The load writes the routes of the selected strain over those of the overlay, without an error. Whether the overlay has
// to win is undecided. A repeated leaf in a flat overlay is refused before that shows.
inline bool loses_its_keyed_routes_to_the_selected_strain(const cell &at)
{
    const bool runtime_routes = writes_single_keyed_routes(at) || (keyed(at) && at.overlay == overlay_kind::whole_runtime);
    return strained(at) && at.place != anchor_place::root && runtime_routes;
}

// docs/api-using.md: "a layer setting cluster/node[1]/route[0]/target replaces route[0] wholly and leaves both route[1]
// and the rest of node[1] in place". Judging a nested keyed collection as part of the instance that encloses it
// contradicts that. In a selected strain the question arises only once the routes of the overlay are kept.
inline bool awaits_the_unit_a_nested_keyed_route_replaces(const cell &at)
{
    return !strained(at) && at.place == anchor_place::under_repeated && writes_single_keyed_routes(at);
}

// docs/api-using.md: anonymous instances "are inherited by all named instances", but the load drops their keyed routes
// without an error. The other leaf shapes are refused before that shows.
inline bool supplies_a_keyed_collection_through_an_anonymous_server(const cell &at)
{
    return strained(at) && keyed(at) && at.place == anchor_place::nested && at.overlay == overlay_kind::whole &&
            at.leaf == leaf_shape::scalar;
}

inline bool gets_no_verdict(const cell &at)
{
    return loses_its_keyed_routes_to_the_selected_strain(at) || awaits_the_unit_a_nested_keyed_route_replaces(at) ||
            supplies_a_keyed_collection_through_an_anonymous_server(at);
}

}

#endif
