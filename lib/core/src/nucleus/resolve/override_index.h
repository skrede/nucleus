#ifndef HPP_GUARD_NUCLEUS_RESOLVE_OVERRIDE_INDEX_H
#define HPP_GUARD_NUCLEUS_RESOLVE_OVERRIDE_INDEX_H

#include "nucleus/resolve/cli_ordinal.h"
#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/ordinal_patches.h"
#include "nucleus/resolve/replacement_index.h"

#include "nucleus/expected.h"

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"

#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/schema_containers.h"

#include <map>
#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>

namespace nucleus {

// The deferred argv ordinals by the instance they address, so that a part of the content finds its own without a scan of all. One
// whose path holds a key is left out, since no load composes a slot at such a path.
class override_index
{
public:
    override_index(const cli_ordinal &overrides, const schema_registry &schema)
            : m_overrides(overrides)
            , m_schema(schema)
            , m_keyed()
            , m_addressed()
    {
    }

    void open()
    {
        m_addressed.clear();
        m_keyed = primary_keyed_container(m_schema.elements());
        for(std::size_t i = 0; i < m_overrides.parked().size(); ++i)
            if(std::string instance = m_overrides.parked()[i].instance(); m_schema.canonical(instance).key.empty())
                m_addressed[std::move(instance)].push_back(i);
    }

    bool addresses(const std::string &instance) const { return m_addressed.contains(instance); }

    std::vector<std::string> addressed_below(const std::string &prefix) const
    {
        std::vector<std::string> instances;
        for(auto at = m_addressed.lower_bound(prefix); at != m_addressed.end() && at->first.starts_with(prefix); ++at)
            instances.push_back(at->first);
        return instances;
    }

    // Applies those that address an instance below one of the prefixes, in the order of the load.
    expected<void, resolve_fold_error> apply(const std::vector<std::string> &prefixes, keyspace &building, provenance &prov, const replacement_index &replaced) const
    {
        std::set<std::size_t> positions;
        for(const std::string &prefix : prefixes)
            for(auto at = m_addressed.lower_bound(prefix); at != m_addressed.end() && at->first.starts_with(prefix); ++at)
                positions.insert(at->second.begin(), at->second.end());
        if(positions.empty())
            return {};
        std::vector<ordinal_patch> inside;
        for(const std::size_t position : positions)
            inside.push_back(m_overrides.parked()[position]);
        return ordinal_patches(inside, replaced, m_keyed).apply(building, prov);
    }

private:
    const cli_ordinal                              &m_overrides;
    const schema_registry                          &m_schema;
    key_path                                        m_keyed;
    std::map<std::string, std::vector<std::size_t>> m_addressed;
};

}

#endif
