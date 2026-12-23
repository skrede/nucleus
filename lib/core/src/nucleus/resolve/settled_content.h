#ifndef HPP_GUARD_NUCLEUS_RESOLVE_SETTLED_CONTENT_H
#define HPP_GUARD_NUCLEUS_RESOLVE_SETTLED_CONTENT_H

#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/composed_content.h"
#include "nucleus/resolve/content_admission.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/replacement_index.h"
#include "nucleus/resolve/ordinal_compaction.h"
#include "nucleus/resolve/content_composition.h"

#include "nucleus/expected.h"

#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"

#include "nucleus/schema/schema_registry.h"

#include <set>
#include <string>
#include <utility>

namespace nucleus {

// Puts what the load composes in the place of what the fold stored, and keeps what the later steps ask about it.
class settled_content
{
public:
    settled_content(keyspace &building, provenance &prov, const schema_registry &schema, const keyed_merge_state &keyed)
            : m_building(building)
            , m_provenance(prov)
            , m_schema(schema)
            , m_keyed(keyed)
            , m_key()
            , m_replaced()
    {
    }

    // By the paths and the ordinals of the settled content.
    const replacement_index &replaced() const { return m_replaced; }

    // Empty when the load names no instance by its key.
    const std::string &key() const { return m_key; }

    expected<void, resolve_fold_error> settle(const content_composition &composition, const composed_instance &instance)
    {
        const std::set<std::string> repeated = m_schema.repeated_container_paths();
        auto                        content  = composition.compose(instance, {repeated, m_keyed.unnamed()});
        if(!content)
            return unexpected(content.error());
        ordinal_compaction(content.value().collections).compact(content.value());
        m_key        = instance.key;
        m_building   = keyspace{};
        m_provenance = provenance{};
        lay(std::move(content).value());
        return {};
    }

    // Without a named instance the stored values stay where the fold put them.
    expected<void, resolve_fold_error> settle_merged(const content_composition &composition)
    {
        const std::set<std::string> repeated = m_schema.repeated_container_paths();
        auto                        content  = composition.compose_merged({{}, {}, nullptr}, {repeated, m_keyed.unnamed()});
        if(!content)
            return unexpected(content.error());
        lay(std::move(content).value());
        return {};
    }

private:
    keyspace                &m_building;
    provenance              &m_provenance;
    const schema_registry   &m_schema;
    const keyed_merge_state &m_keyed;
    std::string              m_key;
    replacement_index        m_replaced;

    void lay(composed_content &&content)
    {
        m_replaced = std::move(content.replaced);
        lay_content(std::move(content), m_building, m_provenance);
    }
};

}

#endif
