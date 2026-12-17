#ifndef HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_UNIQUE_FIELDS_H
#define HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_UNIQUE_FIELDS_H

#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/strain_bucketing.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"

#include "nucleus/schema/schema.h"
#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/schema_containers.h"

#include <map>
#include <string>
#include <vector>

namespace nucleus {

class strain_unique_fields
{
public:
    strain_unique_fields(const keyspace &building, const schema_registry &schema)
            : m_building(building)
            , m_schema(schema)
    {
    }

    // Runs before pruning, so every strain is still visible.
    expected<void, resolve_fold_error>
    check(const key_path &container, const strain_buckets &strains) const
    {
        for(const schema_element &el : m_schema.elements())
        {
            if(!el.unique || el.identity || multiplying_scope(m_schema.elements(), el.container()) != container)
                continue;
            if(auto checked = check_field(container, el, strains); !checked)
                return unexpected(checked.error());
        }
        return {};
    }

private:
    const keyspace        &m_building;
    const schema_registry &m_schema;

    expected<void, resolve_fold_error>
    check_field(const key_path &container, const schema_element &el,
                const strain_buckets &strains) const
    {
        for(const auto &[text, holders] : field_values(container, el, strains))
        {
            if(holders.size() < 2)
                continue;
            return unexpected(error{errc::layering_violation, nucleus::format("unique field '{}' in container '{}' has duplicate "
                                                                              "value '{}' across instances: {}",
                                                                              el.declared_path().relative_to(container).str(), container.str(), text, quoted_list(holders))});
        }
        return {};
    }

    std::map<std::string, std::vector<std::string>>
    field_values(const key_path &container, const schema_element &el,
                 const strain_buckets &strains) const
    {
        const key_path field = el.declared_path().relative_to(container);

        std::map<std::string, std::vector<std::string>> holders;
        for(const auto &[key_value, _] : strains)
        {
            if(const value *v = m_building.find(container.child(key_value).join(field)))
                holders[std::string(v->text())].push_back(key_value);
        }
        return holders;
    }
};

}

#endif
