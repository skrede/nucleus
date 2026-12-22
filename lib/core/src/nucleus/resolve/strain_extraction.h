#ifndef HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_EXTRACTION_H
#define HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_EXTRACTION_H

#include "nucleus/resolve/strain_relay.h"
#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/repeated_sweep.h"
#include "nucleus/resolve/strain_pruning.h"
#include "nucleus/resolve/displaced_values.h"
#include "nucleus/resolve/strain_bucketing.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/relayed_compaction.h"
#include "nucleus/resolve/strain_restoration.h"
#include "nucleus/resolve/strain_scope_bounds.h"

#include "nucleus/expected.h"

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"
#include "nucleus/keyspace/canonical_path.h"

#include "nucleus/schema/schema_registry.h"

#include <string>
#include <vector>

namespace nucleus {

// Leaves one strain of a folded keyspace, in the form the load returns: what the scope admits of it, without the key segment.
class strain_extraction
{
public:
    strain_extraction(keyspace &building, provenance &prov,
                      const schema_registry &schema, repeated_sweep &sweep,
                      const keyed_merge_state &keyed,
                      const displaced_values  &displaced)
            : m_compaction(building, prov, schema, keyed)
            , m_relay(building, prov, sweep, m_compaction, schema, keyed)
            , m_pruning(building, prov, schema, keyed)
            , m_bucketing(building, schema)
            , m_restoration(building, prov, schema, keyed, displaced)
    {
    }

    // `m_relay` is constructed from `m_compaction`, so a copy or a move would leave the relay driving the source's compaction.
    strain_extraction(const strain_extraction &)            = delete;
    strain_extraction &operator=(const strain_extraction &) = delete;
    strain_extraction(strain_extraction &&)                 = delete;
    strain_extraction &operator=(strain_extraction &&)      = delete;
    ~strain_extraction()                                    = default;

    void isolate(const key_path &container, const strain_buckets &strains,
                 const std::string &chosen, const strain_scope_bounds &scope)
    {
        const std::string chosen_prefix = extended_path(container.str(), chosen) + key_path::separator;
        m_pruning.prune(chosen_prefix, scope.identity_path, strains, chosen,
                        scope.policy, scope.defining_layer, scope.wide_ranks);
        m_restoration.restore(chosen_prefix, stored_paths(strains, chosen), scope);
    }

    // The strain is bucketed again because the first bucketing never saw the entries the
    // restoration put back.
    expected<void, resolve_fold_error>
    relay(const key_path &container, const std::string &chosen,
          const strain_scope_bounds &scope)
    {
        return m_relay.relay_strain(stored_paths(m_bucketing.bucket(container), chosen), scope.identity_path,
                                    scope.policy, scope.defining_layer, scope.competing_layer, scope.wide_ranks);
    }

private:
    relayed_compaction m_compaction;
    strain_relay       m_relay;
    strain_pruning     m_pruning;
    strain_bucketing   m_bucketing;
    strain_restoration m_restoration;

    // A strain that the load knows may hold no stored path any more.
    static std::vector<key_path> stored_paths(const strain_buckets &strains, const std::string &chosen)
    {
        const auto stored = strains.find(chosen);
        return stored == strains.end() ? std::vector<key_path>{} : stored->second;
    }
};

}

#endif
