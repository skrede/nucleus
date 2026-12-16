#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SCOPE_FREEZE_KNOWN_FAILING_CELLS_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SCOPE_FREEZE_KNOWN_FAILING_CELLS_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"

#include "feature_matrix/conservation/known_failing_cells.h"

#include "feature_matrix/single_layer/known_failing_cells.h"

namespace nucleus::feature_matrix {

inline bool known_failing_scope_freeze(const cell &at)
{
    return identity_group_at_the_root(at) || refuses_to_load(at) || keyed_collection_ignores_the_strain_scope(at);
}

inline outcome expected_scope_freeze_failure(const cell &at)
{
    if(identity_group_at_the_root(at))
        return outcome::refused_schema;
    return refuses_to_load(at) ? outcome::refused_load : outcome::violated;
}

}

#endif
