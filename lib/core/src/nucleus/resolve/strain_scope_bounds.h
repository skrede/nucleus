#ifndef HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_SCOPE_BOUNDS_H
#define HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_SCOPE_BOUNDS_H

#include "nucleus/strain_scope.h"

#include <set>
#include <cstddef>
#include <string_view>

namespace nucleus {

struct strain_scope_bounds
{
    std::string_view      identity_path;
    strain_scope_policy   policy;
    std::size_t           defining_layer;
    std::size_t           competing_layer;
    std::set<std::size_t> wide_ranks;
    // The layers whose content that names no instance belongs to another one, by the key field it gives.
    std::set<std::size_t> foreign_ranks;
};

// Tested per supplying rank rather than once per strain, because a wide re-open admits only the
// content of the document that declared it.
inline bool scope_excludes(strain_scope_policy policy, std::size_t rank, std::size_t defining_layer,
                           std::size_t competing_layer, const std::set<std::size_t> &wide_ranks)
{
    if(wide_ranks.contains(rank))
        return false;
    if(policy == strain_scope_policy::container_open_until_next_strain)
        return rank >= competing_layer;
    return rank > defining_layer;
}

// Content that names no instance is frozen only under file_level, and a flat source is exempt there: it always wins by plain
// precedence.
inline bool scope_admits_unnamed(const strain_scope_bounds &scope, std::size_t rank, bool chain)
{
    return scope.policy != strain_scope_policy::file_level || !chain || rank <= scope.defining_layer;
}

}

#endif
