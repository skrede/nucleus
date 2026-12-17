#ifndef HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_SLICING_H
#define HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_SLICING_H

#include "nucleus/resolve/strain_relay.h"
#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/repeated_sweep.h"
#include "nucleus/resolve/strain_pruning.h"
#include "nucleus/resolve/displaced_values.h"
#include "nucleus/resolve/strain_bucketing.h"
#include "nucleus/resolve/strain_selection.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/relayed_compaction.h"
#include "nucleus/resolve/strain_layer_rules.h"
#include "nucleus/resolve/strain_restoration.h"
#include "nucleus/resolve/strain_scope_bounds.h"

#include "nucleus/expected.h"
#include "nucleus/strain_scope.h"

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"
#include "nucleus/keyspace/canonical_path.h"

#include "nucleus/schema/schema.h"
#include "nucleus/schema/schema_registry.h"

#include "nucleus/config_source/inherit_declaration.h"

#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <string_view>

namespace nucleus {

// A primary-key value is a transient path segment that keeps instances distinct through the fold.
// It must never survive into the frozen keyspace, where it would make the tree untraversable
// without knowing the key.
class strain_slicing
{
public:
    strain_slicing(keyspace &building, provenance &prov,
                   const schema_registry &schema, repeated_sweep &sweep,
                   const keyed_merge_state               &keyed,
                   const std::vector<ranked_disposition> &dispositions,
                   std::vector<std::string>              &keyed_satisfied,
                   const displaced_values                &displaced)
            : m_schema(schema)
            , m_keyed_satisfied(keyed_satisfied)
            , m_compaction(building, prov, schema, keyed)
            , m_relay(building, prov, sweep, m_compaction, schema, keyed)
            , m_pruning(building, prov, schema, keyed)
            , m_selection(building, prov, schema)
            , m_layer_rules(building, prov, schema, dispositions)
            , m_restoration(building, prov, schema, keyed, displaced)
    {
    }

    // `m_relay` is constructed from `m_compaction`, so a copy or a move would leave the relay driving the source's compaction.
    strain_slicing(const strain_slicing &)            = delete;
    strain_slicing &operator=(const strain_slicing &) = delete;
    strain_slicing(strain_slicing &&)                 = delete;
    strain_slicing &operator=(strain_slicing &&)      = delete;
    ~strain_slicing()                                 = default;

    expected<void, resolve_fold_error>
    slice(const std::optional<std::string> &selection, strain_scope_policy policy)
    {
        if(auto declared = m_selection.require_declared_key(selection); !declared)
            return unexpected(declared.error());

        for(const schema_element &el : m_schema.elements())
        {
            if(!el.identity)
                continue;
            if(auto sliced = slice_container(el, selection, policy); !sliced)
                return sliced;
        }

        return {};
    }

private:
    const schema_registry    &m_schema;
    std::vector<std::string> &m_keyed_satisfied;
    relayed_compaction        m_compaction;
    strain_relay              m_relay;
    strain_pruning            m_pruning;
    strain_selection          m_selection;
    strain_layer_rules        m_layer_rules;
    strain_restoration        m_restoration;

    expected<void, resolve_fold_error>
    slice_container(const schema_element             &el,
                    const std::optional<std::string> &selection,
                    strain_scope_policy               policy)
    {
        const key_path container = el.container();
        const auto     selected  = m_selection.select(container, selection);
        if(!selected)
            return unexpected(selected.error());
        if(selected.value().strains.empty())
            return {};
        return apply_strain(container, el.declared_path().str(),
                            selected.value(), policy);
    }

    expected<void, resolve_fold_error>
    apply_strain(const key_path &container, std::string_view identity_path,
                 const strain_selection::chosen_strain &selected,
                 strain_scope_policy                    policy)
    {
        const strain_buckets &strains        = selected.strains;
        const std::string    &chosen         = selected.chosen;
        const std::size_t     defining_layer = selected.defining_layer;
        const auto            bounds         = m_layer_rules.enforce(container, strains, chosen, defining_layer);
        if(!bounds)
            return unexpected(bounds.error());
        const std::set<std::size_t> &wide          = bounds.value().wide_ranks;
        const std::string            chosen_prefix = extended_path(container.str(), chosen) + key_path::separator;
        m_pruning.prune(chosen_prefix, identity_path, strains, chosen, policy, defining_layer, wide);
        const strain_scope_bounds scope{identity_path, policy, defining_layer,
                                        bounds.value().competitor_layer, wide};
        if(auto r = restore_and_relay(container, chosen_prefix, selected, scope); !r)
            return r;
        m_keyed_satisfied.push_back(container.str());
        return {};
    }

    // The strain is bucketed again because the first bucketing never saw the entries the
    // restoration put back.
    expected<void, resolve_fold_error>
    restore_and_relay(const key_path                        &container,
                      const std::string                     &chosen_prefix,
                      const strain_selection::chosen_strain &selected,
                      const strain_scope_bounds             &scope)
    {
        const std::string &chosen = selected.chosen;
        m_restoration.restore(chosen_prefix, selected.strains.at(chosen), scope);
        const auto restored = m_selection.select(container, chosen);
        if(!restored)
            return unexpected(restored.error());
        return m_relay.relay_strain(restored.value().strains.at(chosen), scope.identity_path,
                                    scope.policy, scope.defining_layer, scope.competing_layer, scope.wide_ranks);
    }
};

}

#endif
