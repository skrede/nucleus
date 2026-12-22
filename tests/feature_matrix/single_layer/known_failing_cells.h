#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SINGLE_LAYER_KNOWN_FAILING_CELLS_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SINGLE_LAYER_KNOWN_FAILING_CELLS_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/mechanism.h"

#include <array>

namespace nucleus::feature_matrix {

// Under the file-level policy that reaches keyed routes outside the strain's container too.
inline bool keyed_collection_ignores_the_strain_scope(const cell &at)
{
    return strained(at) && keyed(at) && (at.place != anchor_place::root || at.strain == strain_kind::file_level);
}

inline constexpr mechanism ignored_strain_scope_mixes_an_instance{
        [](const cell &at)
        { return at.place == anchor_place::under_repeated && keyed_collection_ignores_the_strain_scope(at); },
        outcome::violated, reason_fragments{"1 mixed: path:base.xml + path:derived.xml in cluster/server/node[0];"}};

inline constexpr std::array single_layer_mechanisms{
        ignored_strain_scope_mixes_an_instance};

inline bool known_failing_single_layer(const cell &at)
{
    return listed_in(single_layer_mechanisms, at);
}

}

#endif
