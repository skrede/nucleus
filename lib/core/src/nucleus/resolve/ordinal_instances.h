#ifndef HPP_GUARD_NUCLEUS_RESOLVE_ORDINAL_INSTANCES_H
#define HPP_GUARD_NUCLEUS_RESOLVE_ORDINAL_INSTANCES_H

#include "nucleus/resolve/ordinal_patch.h"
#include "nucleus/resolve/resolve_types.h"

#include "nucleus/expected.h"

#include "nucleus/keyspace/key_path.h"

#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/schema_containers.h"

#include <set>
#include <string>
#include <cstdint>

namespace nucleus {

// The instances of the container with the primary key that the layers name by ordinal. A layer adds fields to such an instance and
// never replaces it, so one that is held stays held.
class ordinal_instances
{
public:
    explicit ordinal_instances(const schema_registry &schema)
            : m_schema(schema)
            , m_keyed()
            , m_held()
    {
    }

    void reset()
    {
        m_keyed = primary_keyed_container(m_schema.elements());
        m_held.clear();
    }

    // Notes the instance that the path names. The anchor of a layer names no new one, so there a layer below has to hold it.
    expected<void, resolve_fold_error> admit(const key_path &path, const layered_handle &layer)
    {
        if(m_keyed.empty() || path.size() <= m_keyed.size() || !path.str().starts_with(m_keyed.str() + "["))
            return {};
        const std::uint64_t ordinal = key_path::ordinal_of(path.segments()[m_keyed.size() - 1]);
        if(layer.handle->anchor_depth() >= m_keyed.size() && !m_held.contains(ordinal))
            return unexpected(ordinal_out_of_range(ordinal, m_keyed.str(), m_held.size()));
        m_held.insert(ordinal);
        return {};
    }

private:
    const schema_registry  &m_schema;
    key_path                m_keyed;
    std::set<std::uint64_t> m_held;
};

}

#endif
