#ifndef HPP_GUARD_NUCLEUS_SCHEMA_ANCHOR_INSTANCES_H
#define HPP_GUARD_NUCLEUS_SCHEMA_ANCHOR_INSTANCES_H

#include "nucleus/schema/instance_paths.h"
#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/schema_containers.h"
#include "nucleus/schema/lacking_instances.h"

#include "nucleus/keyspace/key_path.h"

#include <set>
#include <span>
#include <string>
#include <vector>
#include <optional>

namespace nucleus {

// The instances a minimum at `anchor` is checked on: those that exist, and for every instance of the container that
// multiplies the anchor, or once when nothing does, the one that is missing.
inline std::vector<std::string> anchor_instances(const schema_registry &schema, std::span<const std::string> keys,
                                                 const key_path &anchor)
{
    const std::optional<key_path> multiplied = multiplying_scope(schema.elements(), anchor);
    // instances_of always names the root, which a root-anchored primary key makes an instance like any other.
    if(multiplied && multiplied->empty() && keys.empty())
        return {};
    const key_path                 scope   = multiplied.value_or(key_path{});
    const std::string              rest    = anchor.relative_to(scope).str();
    const std::vector<std::string> present = instances_of(schema, keys, anchor);
    std::set<std::string>          instances(present.begin(), present.end());
    for(const std::string &outer : lacking_instances(schema, keys, scope, anchor))
        instances.insert(join_segment(outer, rest));
    return {instances.begin(), instances.end()};
}

}

#endif
