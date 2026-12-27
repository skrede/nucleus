#ifndef HPP_GUARD_NUCLEUS_SCHEMA_SCHEMA_CONTAINERS_H
#define HPP_GUARD_NUCLEUS_SCHEMA_SCHEMA_CONTAINERS_H

#include "nucleus/schema/schema.h"
#include "nucleus/schema/projection.h"
#include "nucleus/schema/schema_defined_nodes.h"

#include "nucleus/keyspace/key_path.h"

#include <set>
#include <span>
#include <string>
#include <utility>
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

// Empty without a primary key, and for one at the root.
inline key_path primary_keyed_container(std::span<const schema_element> declared)
{
    const auto key = std::ranges::find_if(declared, &schema_element::identity);
    return key == declared.end() ? key_path{} : key->container();
}

// Whether a container can occur more than once: declared repeated, or holding the primary key.
inline bool holds_instances(std::span<const schema_element> declared, const std::string &container)
{
    return has_primary_key(declared, container) || std::ranges::any_of(declared, [&](const schema_element &el)
                                                                       { return el.repeated && el.declared_path().str() == container; });
}

// The innermost container at or above `container` that holds instances. The empty path is the root holding the
// primary key; nullopt means nothing multiplies the container.
inline std::optional<key_path> multiplying_scope(std::span<const schema_element> declared, const key_path &container)
{
    for(key_path at = container;; at = at.parent())
    {
        if(holds_instances(declared, at.str()))
            return at;
        if(at.empty())
            return std::nullopt;
    }
}

// Paths of the repeated elements that hold anything, be it an element or a path declared on its own.
inline std::set<std::string> repeated_containers(std::span<const schema_element> declared, const schema_defined_nodes &defined)
{
    std::set<std::string> containers;
    for(const schema_element &el : declared)
        if(std::string path = el.declared_path().str(); el.repeated && defined.has_child(path))
            containers.insert(std::move(path));
    return containers;
}

// The projection a source consults to render repeatable keyed containers: for
// every primary-key element, its parent container path mapped to the key field
// name; and for every repeated element, its declared path. Built from the
// declared elements so the source need never see the registry -- the fold hands it
// across at resolve time.
inline schema_projection projection_of(std::span<const schema_element> declared, const schema_defined_nodes &defined)
{
    schema_projection proj(defined);
    for(const schema_element &el : declared)
    {
        if(el.identity)
            proj.set_key(el.container().str(), el.name);
        if(el.repeated)
            proj.set_repeated(el.declared_path().str());
    }
    for(const std::string &path : repeated_containers(declared, defined))
        proj.set_repeated_container(path);
    return proj;
}

}

#endif
