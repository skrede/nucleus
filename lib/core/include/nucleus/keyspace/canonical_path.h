#ifndef HPP_GUARD_NUCLEUS_KEYSPACE_CANONICAL_PATH_H
#define HPP_GUARD_NUCLEUS_KEYSPACE_CANONICAL_PATH_H

#include "nucleus/keyspace/key_path.h"

#include <string>
#include <utility>
#include <algorithm>
#include <string_view>

namespace nucleus {

struct canonical_path
{
    // Ordinals stripped and the key dropped, so it compares against declared paths.
    std::string declared;
    // Ordinals kept and the key dropped.
    std::string unified;
    std::string key;
    bool        ends_in_key;
};

inline std::string extended_path(std::string_view path, std::string_view segment)
{
    std::string extended(path);
    if(!extended.empty())
        extended += key_path::separator;
    return extended.append(segment);
}

// Beneath a keyed container one segment that is neither indexed nor declared is the key. A second one
// directly after it is kept, which leaves the path undeclared.
template<typename IsKeyed, typename IsDeclared>
canonical_path canonical_path_of(std::string_view path, IsKeyed is_keyed, IsDeclared is_declared)
{
    canonical_path result{std::string{}, std::string{}, std::string{}, false};
    bool           crossed = false;
    while(!path.empty())
    {
        const std::string_view segment  = path.substr(0, path.find(key_path::separator));
        const bool             indexed  = key_path::is_indexed_segment(segment);
        std::string            declared = extended_path(result.declared, indexed ? key_path::base_name(segment) : segment);
        path.remove_prefix(std::min(path.size(), segment.size() + 1));
        crossed            = !crossed && !indexed && is_keyed(std::as_const(result.declared)) && !is_declared(std::as_const(declared));
        result.ends_in_key = crossed;
        if(crossed)
        {
            result.key = segment;
            continue;
        }
        result.declared = std::move(declared);
        result.unified  = extended_path(result.unified, segment);
    }
    return result;
}

}

#endif
