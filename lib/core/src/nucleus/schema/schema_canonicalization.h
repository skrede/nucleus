#ifndef HPP_GUARD_NUCLEUS_SCHEMA_SCHEMA_CANONICALIZATION_H
#define HPP_GUARD_NUCLEUS_SCHEMA_SCHEMA_CANONICALIZATION_H

#include "nucleus/schema/schema.h"
#include "nucleus/schema/schema_containers.h"
#include "nucleus/schema/schema_defined_nodes.h"

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/canonical_path.h"
#include "nucleus/keyspace/key_value_rule.h"

#include <set>
#include <span>
#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <algorithm>
#include <string_view>

namespace nucleus {

// The concrete instance path `path` names under `container`: the container
// extended by the one segment directly beneath it. Empty unless `path` is
// strictly longer than `container` and descends from it -- the length bound is
// enforced here, and it is what keeps the prefix comparison and the trailing
// index within the shorter segment vector.
inline std::string instance_under(const key_path &container, const key_path &path)
{
    if(path.size() <= container.size())
        return {};
    const std::vector<std::string> &outer = container.segments();
    const std::vector<std::string> &inner = path.segments();
    if(!std::equal(outer.begin(), outer.end(), inner.begin()))
        return {};
    std::string instance = container.str();
    if(!instance.empty())
        instance += key_path::separator;
    return instance + inner[outer.size()];
}

inline canonical_path canonical_in(std::string_view path, std::span<const schema_element> declared,
                                   const schema_defined_nodes &defined)
{
    return canonical_path_of(
            path, [&](const std::string &container)
            { return has_primary_key(declared, container); },
            [&](const std::string &node)
            { return defined.contains_text(node); });
}

inline std::optional<std::string> key_fault_in(std::string_view container, std::string_view key, const schema_defined_nodes &defined)
{
    return key_value_fault(container, key, [&](const std::string &node)
                           { return defined.contains_text(node); });
}

// Whether `path` addresses content of a keyed instance of `container`: the
// container has a primary key and the path extends it by a transient key segment
// (one that is not itself a declared node). The identity presence check accepts
// such a path -- the key's value survives structurally as the instance's segment,
// not as a leaf.
inline bool keyed_instance_path(const key_path &container, const key_path &path,
                                std::span<const schema_element> declared,
                                const schema_defined_nodes     &defined)
{
    if(path.size() <= container.size() || !has_primary_key(declared, container.str()))
        return false;
    const std::string instance = instance_under(container, path);
    return !instance.empty() && !defined.contains_text(instance);
}

inline bool ordinal_segment(const std::string &segment)
{
    const bool padded = segment.size() > 1 && segment.starts_with('0');
    return !segment.empty() && !padded && std::ranges::all_of(segment, [](char c)
                                                              { return c >= '0' && c <= '9'; });
}

// The declared path that a flag addresses: "cluster/node/endpoint/port" for "cluster/node/0/endpoint/port" and for
// "cluster/node[0]/endpoint/port". Nothing if a bracket stands on an element that does not repeat.
inline std::optional<std::string> without_ordinals(const key_path &path, std::span<const schema_element> declared,
                                                   const std::set<std::string> &containers)
{
    std::string collapsed;
    bool        awaits_ordinal = false;
    for(const std::string &segment : path.segments())
    {
        if(std::exchange(awaits_ordinal, false) && ordinal_segment(segment))
            continue;
        if(!collapsed.empty())
            collapsed += key_path::separator;
        collapsed += key_path::base_name(segment);
        const bool indexed = key_path::is_indexed_segment(segment);
        if(indexed && !holds_instances(declared, collapsed))
            return std::nullopt;
        awaits_ordinal = !indexed && containers.contains(collapsed);
    }
    return collapsed;
}

// A node that only a deeper declared path implies is recognized only where the path holds an ordinal.
inline bool recognizes_with_ordinal(const key_path                 &path,
                                    std::span<const schema_element> declared,
                                    const schema_defined_nodes     &defined)
{
    if(defined.declares(path.str()))
        return true;
    const std::optional<std::string> addressed = without_ordinals(path, declared, repeated_containers(declared, defined));
    return addressed && *addressed != path.str() && defined.contains_text(*addressed);
}

}

#endif
