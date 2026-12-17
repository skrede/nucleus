#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_RUN_SET_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_RUN_SET_H

#include "feature_matrix/axes.h"
#include "feature_matrix/pairwise.h"

#include <set>
#include <vector>
#include <iterator>
#include <algorithm>
#include <functional>

namespace nucleus::feature_matrix {

inline bool hot_spot(const cell &at)
{
    const bool one_document = !strained(at) && at.overlay == overlay_kind::no_overlay;
    const bool flat_overlay = at.overlay == overlay_kind::indexed || at.overlay == overlay_kind::unindexed;
    if(keyed(at) && (at.leaf == leaf_shape::repeated_leaf || at.overlay == overlay_kind::whole))
        return true;
    if(one_document && at.leaf == leaf_shape::repeated_leaf)
        return true;
    return strained(at) && at.leaf == leaf_shape::container && flat_overlay;
}

inline const std::vector<cell> &run_set()
{
    static const std::vector<cell> cells = []
    {
        const std::vector<cell> candidates = legal_cells();
        std::vector<cell>       picked     = pairwise_cells(candidates);
        std::ranges::copy_if(candidates, std::back_inserter(picked), hot_spot);
        const std::set<cell> distinct(picked.begin(), picked.end());
        return std::vector<cell>(distinct.begin(), distinct.end());
    }();
    return cells;
}

inline cell without_artifact(cell at)
{
    at.artifact = artifact_kind::xml;
    return at;
}

inline cell schema_shape(cell at)
{
    at.strain  = strained(at) ? strain_kind::closed : strain_kind::no_strain;
    at.overlay = overlay_kind::no_overlay;
    return without_artifact(at);
}

inline std::vector<cell> projected(const std::vector<cell> &cells, const std::function<cell(cell)> &representative)
{
    std::set<cell> distinct;
    std::ranges::transform(cells, std::inserter(distinct, distinct.end()), representative);
    return {distinct.begin(), distinct.end()};
}

// For an invariant that reads no artifact.
inline std::vector<cell> artifact_free_cells()
{
    return projected(run_set(), without_artifact);
}

// For an invariant that reads only the mode, the presence of a strain, the leaf shape and the anchor.
inline std::vector<cell> schema_shape_cells()
{
    return projected(legal_cells(), schema_shape);
}

struct cell_split
{
    std::vector<cell> listed;
    std::vector<cell> unlisted;
};

inline cell_split split_by(const std::vector<cell> &cells, const std::function<bool(const cell &)> &rule)
{
    cell_split split;
    for(const cell &at : cells)
        (rule(at) ? split.listed : split.unlisted).push_back(at);
    return split;
}

}

#endif
