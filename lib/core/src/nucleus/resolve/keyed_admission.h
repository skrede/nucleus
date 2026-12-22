#ifndef HPP_GUARD_NUCLEUS_RESOLVE_KEYED_ADMISSION_H
#define HPP_GUARD_NUCLEUS_RESOLVE_KEYED_ADMISSION_H

#include "nucleus/resolve/displaced_values.h"

#include "nucleus/strain_scope.h"

#include "nucleus/keyspace/key_path.h"

#include "nucleus/schema/schema.h"
#include "nucleus/schema/schema_registry.h"

#include <map>
#include <string>
#include <cstddef>
#include <algorithm>

namespace nucleus {

// A sweep inside a primary-keyed instance, or one by an inheritance chain under file_level when the space has a primary key, is
// not counted: the strain scope that would judge it is known only during the slice. The slice removes what such a sweep replaced,
// but a load without a named instance has no slice, and `unite` has compared the identifiers before it. Known limitations.
class keyed_admission
{
public:
    keyed_admission(const displaced_values &displaced, const schema_registry &schema, strain_scope_policy policy)
            : m_replaced(counted_sweeps(displaced, schema, policy == strain_scope_policy::file_level && declares_primary_key(schema)))
    {
    }

    std::size_t replaced_at(const std::string &container) const
    {
        std::size_t highest = 0;
        for(std::size_t end = container.find(key_path::separator); end != std::string::npos; end = container.find(key_path::separator, end + 1))
            if(const auto it = m_replaced.find(container.substr(0, end)); it != m_replaced.end())
                highest = std::max(highest, it->second);
        return highest;
    }

private:
    std::map<std::string, std::size_t> m_replaced;

    static std::map<std::string, std::size_t> counted_sweeps(const displaced_values &displaced, const schema_registry &schema,
                                                             bool defer_chain_sweeps)
    {
        std::map<std::string, std::size_t> replaced;
        for(const swept_unit &sweep : displaced.sweeps())
        {
            if((defer_chain_sweeps && sweep.swept_by_chain) || !schema.canonical(sweep.unit.str()).key.empty())
                continue;
            std::size_t &rank = replaced[sweep.unit.str()];
            rank              = std::max(rank, sweep.swept_by);
        }
        return replaced;
    }

    static bool declares_primary_key(const schema_registry &schema)
    {
        return std::ranges::any_of(schema.elements(), [](const schema_element &el)
                                   { return el.identity; });
    }
};

}

#endif
