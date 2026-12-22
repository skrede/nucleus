#ifndef HPP_GUARD_NUCLEUS_RESOLVE_KEYED_COLLECTION_MERGE_H
#define HPP_GUARD_NUCLEUS_RESOLVE_KEYED_COLLECTION_MERGE_H

#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/keyed_admission.h"
#include "nucleus/resolve/displaced_values.h"
#include "nucleus/resolve/keyed_merge_rules.h"
#include "nucleus/resolve/keyed_merge_state.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"
#include "nucleus/strain_scope.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"

#include "nucleus/schema/schema.h"
#include "nucleus/schema/schema_registry.h"

#include <map>
#include <string>
#include <vector>
#include <cstddef>

namespace nucleus {

// Merges by the identity-group key value, never by ordinal; replace_by_ordinal never arrives here,
// because it stays on the fold's sweep path.
class keyed_collection_merge
{
public:
    keyed_collection_merge(keyspace &building, provenance &prov, keyed_merge_state &keyed, const displaced_values &displaced,
                           const schema_registry &schema)
            : m_building(building)
            , m_provenance(prov)
            , m_keyed(keyed)
            , m_laid()
            , m_schema(schema)
            , m_displaced(displaced)
    {
    }

    // Runs between fold() and slice(), so the merge sees every layer while the key is still
    // present; slice() later strips the transient strain-key segments. The accumulator is left
    // intact and what an earlier run laid is withdrawn first, so the merge can run again.
    expected<void, resolve_fold_error> merge(strain_scope_policy policy)
    {
        withdraw_laid();
        const keyed_admission admission(m_displaced, m_schema, policy);
        for(const auto &[container, entries] : m_keyed.accumulator())
        {
            const std::size_t                                            replaced_at = admission.replaced_at(container);
            std::vector<const keyed_merge_state::keyed_instance_entry *> admitted;
            for(const keyed_merge_state::keyed_instance_entry &entry : entries)
                if(entry.source_rank >= replaced_at)
                    admitted.push_back(&entry);
            if(auto merged = merge_container(container, admitted); !merged)
                return merged;
        }
        return {};
    }

private:
    keyspace               &m_building;
    provenance             &m_provenance;
    keyed_merge_state      &m_keyed;
    std::vector<key_path>   m_laid;
    const schema_registry  &m_schema;
    const displaced_values &m_displaced;

    expected<void, resolve_fold_error>
    merge_container(const std::string &container, const std::vector<const keyed_merge_state::keyed_instance_entry *> &admitted)
    {
        const std::string                                                            &canonical = m_keyed.canonical_of_actual(container);
        const std::string                                                            &field     = m_keyed.field_of(canonical);
        std::map<keyed_merge_rules::instance_key, keyed_merge_rules::merged_instance> grouped   = keyed_merge_rules::group_by_instance(admitted, field);
        const std::vector<keyed_merge_rules::merged_instance *>                       instances =
                keyed_merge_rules::ordered_instances(grouped);
        if(auto keyed = keyed_merge_rules::require_merge_key(instances, canonical, field); !keyed)
            return unexpected(keyed.error());
        auto survivors = m_keyed.mode_of(canonical) == merge_mode::unite
                ? keyed_merge_rules::united_survivors(instances, canonical, field)
                : keyed_merge_rules::replaced_survivors(instances, canonical, field);
        if(!survivors)
            return unexpected(survivors.error());
        return reindex(container, survivors.value());
    }

    void withdraw_laid()
    {
        for(const key_path &path : m_laid)
        {
            m_building.remove(path);
            m_provenance.forget(path.str());
        }
        m_laid.clear();
    }

    expected<void, resolve_fold_error> reindex(const std::string &container, const std::vector<keyed_merge_rules::merged_instance *> &survivors)
    {
        std::size_t new_ordinal = 0;
        for(const keyed_merge_rules::merged_instance *mi : survivors)
        {
            const std::string base = container + "[" + std::to_string(new_ordinal++) + "]";
            for(const keyed_merge_state::keyed_instance_entry *leaf : mi->leaves)
                if(auto laid = lay(leaf->suffix.empty() ? base : base + key_path::separator + leaf->suffix, *leaf); !laid)
                    return laid;
        }
        return {};
    }

    expected<void, resolve_fold_error> lay(const std::string &path, const keyed_merge_state::keyed_instance_entry &leaf)
    {
        auto parsed = key_path::parse(path);
        if(!parsed)
            return unexpected(error{errc::malformed_source, nucleus::format("internal invariant violation: re-parsed path failed to parse "
                                                                            "in merge_keyed_collections()'s rebuild: '{}'",
                                                                            path)});
        m_building.set(parsed.value(), value::owned(leaf.value));
        m_provenance.record(path, leaf.prov);
        m_laid.push_back(std::move(parsed).value());
        return {};
    }
};

}

#endif
