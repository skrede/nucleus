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

// `instance` as it reads in the content that names no instance of `container`.
inline std::string unnamed_twin(const std::string &instance, const std::string &container)
{
    const std::string rest = instance.substr(container.size());
    return container + rest.substr(rest.starts_with('[') ? rest.find(']') + 1 : 0);
}

inline std::set<std::string> holding_instances(const schema_registry &schema, std::span<const std::string> keys,
                                               const key_path &scope, const key_path &at)
{
    std::set<std::string> holding;
    for(const std::string &held : instances_of(schema, keys, at))
        holding.insert(held.empty() ? held : instance_prefix(schema, key_path::parse(held).value(), scope.str()));
    return holding;
}

// The instances of `scope` that lack `at`. Beside instances named by ordinal, the content that names none lacks nothing, and an
// instance does not lack what that content holds.
inline std::vector<std::string> lacking_instances(const schema_registry &schema, std::span<const std::string> keys,
                                                  const key_path &scope, const key_path &at)
{
    const std::set<std::string> holding = holding_instances(schema, keys, scope, at);
    const key_path              named   = ordinal_named_container(schema, keys);
    std::vector<std::string>    lacking = instances_of(schema, keys, scope);
    std::erase_if(lacking, [&](const std::string &instance)
                  {
        if(holding.contains(instance) || named.empty() || !scope.starts_with(named))
            return holding.contains(instance);
        const std::string twin = unnamed_twin(instance, named.str());
        return twin == instance || holding.contains(twin); });
    return lacking;
}

}

#endif
