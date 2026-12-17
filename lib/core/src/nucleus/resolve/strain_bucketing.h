#ifndef HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_BUCKETING_H
#define HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_BUCKETING_H

#include "nucleus/format.h"

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"

#include "nucleus/schema/schema_registry.h"

#include <map>
#include <string>
#include <vector>

namespace nucleus {

// One container's keyed instances, bucketed by primary-key value.
using strain_buckets = std::map<std::string, std::vector<key_path>>;

inline std::string quoted_list(const std::vector<std::string> &values)
{
    std::string listed;
    for(const std::string &v : values)
    {
        if(!listed.empty())
            listed += ", ";
        listed += nucleus::format("'{}'", v);
    }
    return listed;
}

inline std::string strain_values(const strain_buckets &strains)
{
    std::vector<std::string> values;
    values.reserve(strains.size());
    for(const auto &[key_value, _] : strains)
        values.push_back(key_value);
    return quoted_list(values);
}

class strain_bucketing
{
public:
    strain_bucketing(const keyspace &building, const schema_registry &schema)
            : m_building(building)
            , m_schema(schema)
    {
    }

    // paths() is a snapshot, so the caller may mutate the keyspace while holding the buckets. An indexed
    // segment names an instance of a repeated child, never a key.
    strain_buckets bucket(const key_path &container) const
    {
        strain_buckets strains;
        for(const key_path &path : m_building.paths())
        {
            if(!path.starts_with(container) || !m_schema.keyed_instance_path(container, path))
                continue;
            const std::string &key = path.segments()[container.size()];
            if(!key_path::is_indexed_segment(key))
                strains[key].push_back(path);
        }
        return strains;
    }

private:
    const keyspace        &m_building;
    const schema_registry &m_schema;
};

}

#endif
