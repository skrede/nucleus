#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SINGLE_LAYER_UNJUDGED_CELLS_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SINGLE_LAYER_UNJUDGED_CELLS_H

#include "feature_matrix/axes.h"

namespace nucleus::feature_matrix {

inline bool writes_flat_routes(const cell &at)
{
    return at.overlay == overlay_kind::indexed || at.overlay == overlay_kind::unindexed;
}

// docs/api-using.md: "a layer setting cluster/node[1]/route[0]/target replaces route[0] wholly and leaves both route[1]
// and the rest of node[1] in place". Judging a nested keyed collection as part of the instance that encloses it
// contradicts that for these cells.
inline bool writes_only_the_nested_keyed_collection(const cell &at)
{
    return keyed(at) && at.place == anchor_place::under_repeated &&
            (writes_flat_routes(at) || at.overlay == overlay_kind::nested_only);
}

// The load drops such a write without an error. Whether the write has to apply is undecided.
inline bool writes_a_keyed_collection_into_the_selected_strain(const cell &at)
{
    return strained(at) && keyed(at) && at.place == anchor_place::nested && writes_flat_routes(at);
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
    return writes_only_the_nested_keyed_collection(at) || writes_a_keyed_collection_into_the_selected_strain(at) ||
            supplies_a_keyed_collection_through_an_anonymous_server(at);
}

}

#endif
