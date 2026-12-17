#ifndef HPP_GUARD_NUCLEUS_SCHEMA_SCHEMA_CONTAINERS_H
#define HPP_GUARD_NUCLEUS_SCHEMA_SCHEMA_CONTAINERS_H

#include "nucleus/schema/schema.h"
#include "nucleus/schema/projection.h"
#include "nucleus/schema/schema_defined_nodes.h"

#include "nucleus/keyspace/key_path.h"

#include <set>
#include <span>
#include <string>
#include <optional>
#include <algorithm>

namespace nucleus {

// Whether a container path has a declared primary key -- the test that makes a
// path segment under it eligible to be a transient key value.
inline bool has_primary_key(std::span<const schema_element> declared,
                            const std::string              &container)
{
    return std::ranges::any_of(declared, [&](const schema_element &el)
                               { return el.identity && el.container().str() == container; });
}

// The innermost container at or above `container` that can occur more than once: declared repeated, or holding the
// primary key. The empty path is the root holding the primary key; nullopt means nothing multiplies the container.
inline std::optional<key_path> multiplying_scope(std::span<const schema_element> declared, const key_path &container)
{
    const auto multiplies = [&](const key_path &at)
    {
        return has_primary_key(declared, at.str()) || std::ranges::any_of(declared, [&](const schema_element &el)
                                                                          { return el.repeated && el.declared_path() == at; });
    };
    for(key_path at = container;; at = at.parent())
    {
        if(multiplies(at))
            return at;
        if(at.empty())
            return std::nullopt;
    }
}

// Paths of repeated elements that are containers (at least one other element is
// anchored under them).
inline std::set<std::string> repeated_containers(std::span<const schema_element> declared)
{
    std::set<std::string> containers;
    for(const schema_element &el : declared)
    {
        if(!el.repeated)
            continue;
        const std::string dp = el.declared_path().str();
        for(const schema_element &child : declared)
        {
            if(child.container().str() == dp)
            {
                containers.insert(dp);
                break;
            }
        }
    }
    return containers;
}

// The projection a source consults to render repeatable keyed containers: for
// every primary-key element, its parent container path mapped to the key field
// name; and for every repeated container, its declared path. Built from the
// declared elements so the source need never see the registry -- the fold hands it
// across at resolve time.
inline schema_projection projection_of(std::span<const schema_element> declared, const schema_defined_nodes &defined)
{
    schema_projection proj(defined);
    for(const schema_element &el : declared)
    {
        if(el.identity)
            proj.set_key(el.container().str(), el.name);
    }
    for(const std::string &path : repeated_containers(declared))
        proj.set_repeated_container(path);
    return proj;
}

}

#endif
