#ifndef HPP_GUARD_NUCLEUS_SCHEMA_LACKING_INSTANCES_H
#define HPP_GUARD_NUCLEUS_SCHEMA_LACKING_INSTANCES_H

#include "nucleus/schema/schema.h"
#include "nucleus/schema/instance_paths.h"
#include "nucleus/schema/schema_registry.h"

#include "nucleus/keyspace/key_path.h"

#include <set>
#include <span>
#include <string>
#include <vector>
#include <algorithm>

namespace nucleus {

// The container that holds the primary key when the configuration names instances of it by ordinal, else empty.
inline key_path ordinal_named_container(const schema_registry &schema, std::span<const std::string> keys)
{
    for(const schema_element &el : schema.elements())
        if(el.identity && std::ranges::any_of(instances_of(schema, keys, el.container()), [](const std::string &instance)
                                              { return instance.ends_with(']'); }))
            return el.container();
    return {};
}

inline std::set<std::string> holding_instances(const schema_registry &schema, std::span<const std::string> keys,
                                               const key_path &scope, const key_path &at)
{
    std::set<std::string> holding;
    for(const std::string &held : instances_of(schema, keys, at))
        holding.insert(held.empty() ? held : instance_prefix(schema, key_path::parse(held).value(), scope.str()));
    return holding;
}

inline std::vector<std::string> lacking_instances(const schema_registry &schema, std::span<const std::string> keys,
                                                  const key_path &scope, const key_path &at)
{
    const std::set<std::string> holding = holding_instances(schema, keys, scope, at);
    std::vector<std::string>    lacking = instances_of(schema, keys, scope);
    std::erase_if(lacking, [&holding](const std::string &instance)
                  { return holding.contains(instance); });
    return lacking;
}

}

#endif
