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

// docs/api-using.md: anonymous instances "are inherited by all named instances", but the load drops their keyed routes
// without an error.
inline bool supplies_a_keyed_collection_through_an_anonymous_server(const cell &at)
{
    return strained(at) && keyed(at) && at.place != anchor_place::root && at.overlay == overlay_kind::whole;
}

inline bool gets_no_verdict(const cell &at)
{
    return loses_its_keyed_routes_to_the_selected_strain(at) || supplies_a_keyed_collection_through_an_anonymous_server(at);
}

}

#endif
