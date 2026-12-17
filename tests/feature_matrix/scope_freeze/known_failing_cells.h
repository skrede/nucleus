#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SCOPE_FREEZE_KNOWN_FAILING_CELLS_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SCOPE_FREEZE_KNOWN_FAILING_CELLS_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/mechanism.h"

#include "feature_matrix/conservation/known_failing_cells.h"

#include "feature_matrix/single_layer/known_failing_cells.h"

#include <array>

namespace nucleus::feature_matrix {

inline constexpr mechanism ignored_strain_scope_admits_routes{
        keyed_collection_ignores_the_strain_scope, outcome::violated, reason_fragments{"the second document gave only routes:"}};

inline constexpr std::array scope_freeze_mechanisms{
        identity_group_at_the_root,
        anonymous_server_loses_the_ordinals_of_a_container,
        anonymous_server_loses_the_ordinals_of_a_hop,
        keyed_merge_drops_the_ordinals_of_a_leaf,
        flat_grouping_splits_a_repeated_leaf,
        ignored_strain_scope_admits_routes};

inline bool known_failing_scope_freeze(const cell &at)
{
    return listed_in(scope_freeze_mechanisms, at);
}

}

#endif
