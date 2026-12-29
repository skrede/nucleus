#ifndef HPP_GUARD_NUCLEUS_RESOLVE_OVERRIDE_INDEX_H
#define HPP_GUARD_NUCLEUS_RESOLVE_OVERRIDE_INDEX_H

#include "nucleus/resolve/cli_ordinal.h"
#include "nucleus/resolve/given_lists.h"
#include "nucleus/resolve/ordinal_patch.h"
#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/ordinal_patches.h"
#include "nucleus/resolve/content_admission.h"

#include "nucleus/expected.h"

#include "nucleus/keyspace/key_path.h"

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
    using positions = std::map<std::string, std::vector<std::size_t>>;

public:
    override_index(const cli_ordinal &overrides, const schema_registry &schema)
            : m_overrides(overrides)
            , m_schema(schema)
            , m_keyed()
            , m_stored()
            , m_addressed()
            , m_documents()
    {
    }

    void open()
    {
        m_stored.clear();
        m_addressed.clear();
        m_documents.clear();
        m_keyed = primary_keyed_container(m_schema.elements());
        for(std::size_t i = 0; i < m_overrides.parked().size(); ++i)
            if(std::string instance = m_overrides.parked()[i].instance(); m_schema.canonical(instance).key.empty())
                m_addressed[std::move(instance)].push_back(i);
        for(const ordinal_patch &patch : m_overrides.parked())
            if(patch.prov.inheritance_layer)
                m_documents.insert(patch.prov.rank);
        for(std::size_t i = 0; i < m_overrides.stored().size(); ++i)
            m_stored[m_overrides.stored()[i].list + "["].push_back(i);
    }

    // The ranks of the documents that hold overrides.
    const std::set<std::size_t> &document_ranks() const { return m_documents; }

    bool addresses(const std::string &instance) const { return m_addressed.contains(instance); }

    std::vector<std::string> addressed_below(const std::string &prefix) const
    {
        std::vector<std::string> instances;
        for(auto at = m_addressed.lower_bound(prefix); at != m_addressed.end() && at->first.starts_with(prefix); ++at)
            instances.push_back(at->first);
        return instances;
    }

    // Those that address an instance below one of the prefixes, in the order of the load.
    patch_references below(const std::vector<std::string> &prefixes) const
    {
        patch_references inside;
        for(const std::size_t position : found_below(m_addressed, prefixes))
            inside.emplace_back(m_overrides.parked()[position]);
        return inside;
    }

    expected<void, resolve_fold_error> apply(const std::vector<std::string> &prefixes, const composed_instance &instance, const overridden_content &content) const
    {
        patch_references inside = below(prefixes);
        std::erase_if(inside, [&instance](const ordinal_patch &patch)
                      { return !content_admission::admits_override(instance, patch.prov); });
        std::vector<stored_elements> stored;
        for(const std::size_t position : found_below(m_stored, prefixes))
            if(auto seen = m_overrides.seen(m_overrides.stored()[position], instance))
                stored.push_back(std::move(seen).value());
        return ordinal_patches(std::move(inside), stored, content, m_keyed).apply();
    }

private:
    const cli_ordinal     &m_overrides;
    const schema_registry &m_schema;
    key_path               m_keyed;
    // By the path up to the ordinal of an element.
    positions             m_stored;
    positions             m_addressed;
    std::set<std::size_t> m_documents;

    static std::set<std::size_t> found_below(const positions &index, const std::vector<std::string> &prefixes)
    {
        std::set<std::size_t> found;
        for(const std::string &prefix : prefixes)
            for(auto at = index.lower_bound(prefix); at != index.end() && at->first.starts_with(prefix); ++at)
                found.insert(at->second.begin(), at->second.end());
        return found;
    }
};

}

#endif
