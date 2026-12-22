#ifndef HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_SLICING_H
#define HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_SLICING_H

#include "nucleus/resolve/cli_ordinal.h"
#include "nucleus/resolve/sweep_index.h"
#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/strain_ledger.h"
#include "nucleus/resolve/strain_preview.h"
#include "nucleus/resolve/container_marks.h"
#include "nucleus/resolve/composed_content.h"
#include "nucleus/resolve/displaced_values.h"
#include "nucleus/resolve/strain_selection.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/content_admission.h"
#include "nucleus/resolve/ordinal_compaction.h"
#include "nucleus/resolve/strain_layer_rules.h"
#include "nucleus/resolve/content_composition.h"
#include "nucleus/resolve/strain_scope_bounds.h"
#include "nucleus/resolve/strain_unique_fields.h"

#include "nucleus/expected.h"
#include "nucleus/strain_scope.h"

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"

#include "nucleus/schema/schema.h"
#include "nucleus/schema/schema_registry.h"

#include "nucleus/config_source/inherit_declaration.h"

#include "nucleus/tokenizer/substitution_budget.h"
#include "nucleus/tokenizer/tree_tokenizer_registry.h"

#include <set>
#include <string>
#include <vector>
#include <utility>
#include <optional>

namespace nucleus {

// A primary-key value is a transient path segment that keeps instances distinct through the fold.
// It must never survive into the frozen keyspace, where it would make the tree untraversable
// without knowing the key.
class strain_slicing
{
public:
    strain_slicing(keyspace &building, provenance &prov,
                   const schema_registry                 &schema,
                   const keyed_merge_state               &keyed,
                   const std::vector<ranked_disposition> &dispositions,
                   std::vector<std::string>              &keyed_satisfied,
                   const displaced_values                &displaced,
                   const cli_ordinal                     &overrides,
                   const tree_tokenizer_registry         &tree_tokenizer,
                   const substitution_budget             &budget,
                   const container_marks                 &marks,
                   const strain_ledger                   &ledger)
            : m_building(building)
            , m_provenance(prov)
            , m_ledger(ledger)
            , m_schema(schema)
            , m_keyed(keyed)
            , m_displaced(displaced)
            , m_keyed_satisfied(keyed_satisfied)
            , m_composition(building, prov, schema, keyed, displaced, ledger)
            , m_preview(building, prov, schema, marks, keyed, ledger, displaced, overrides, tree_tokenizer, budget)
            , m_selection(schema)
            , m_layer_rules(prov, dispositions)
            , m_unique(building, schema, m_layer_rules, m_preview)
    {
    }

    // `m_unique` reads its siblings, so a copy or a move would leave it reading the source's.
    strain_slicing(const strain_slicing &)            = delete;
    strain_slicing &operator=(const strain_slicing &) = delete;
    strain_slicing(strain_slicing &&)                 = delete;
    strain_slicing &operator=(strain_slicing &&)      = delete;
    ~strain_slicing()                                 = default;

    expected<void, resolve_fold_error>
    slice(const std::optional<std::string> &selection, strain_scope_policy policy)
    {
        if(m_ledger.strains().empty())
            if(auto laid = lay_merged(); !laid)
                return laid;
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
    keyspace                 &m_building;
    provenance               &m_provenance;
    const strain_ledger      &m_ledger;
    const schema_registry    &m_schema;
    const keyed_merge_state  &m_keyed;
    const displaced_values   &m_displaced;
    std::vector<std::string> &m_keyed_satisfied;
    content_composition       m_composition;
    strain_preview            m_preview;
    strain_selection          m_selection;
    strain_layer_rules        m_layer_rules;
    strain_unique_fields      m_unique;

    expected<void, resolve_fold_error>
    slice_container(const schema_element             &el,
                    const std::optional<std::string> &selection,
                    strain_scope_policy               policy)
    {
        const key_path         container     = el.container();
        const std::string      identity_path = el.declared_path().str();
        const sliced_container sliced{container, identity_path, m_ledger, policy};
        if(auto checked = check_merged(sliced); !checked)
            return checked;
        const auto selected = m_selection.select(container, m_ledger, selection);
        if(!selected)
            return unexpected(selected.error());
        if(selected.value().chosen.empty())
            return {};
        return apply_strain(sliced, selected.value());
    }

    expected<void, resolve_fold_error>
    apply_strain(const sliced_container &sliced, const strain_selection::chosen_strain &selected)
    {
        const key_path    &container = sliced.container;
        const std::string &chosen    = selected.chosen;
        if(auto reopened = m_layer_rules.check_reopen(container, m_ledger); !reopened)
            return reopened;
        if(auto unique = m_unique.check(sliced); !unique)
            return unique;
        const strain_scope_bounds scope = m_layer_rules.scope_of(sliced, chosen, selected.defining_layer);
        if(auto settled = settle({own_prefix_of(container, chosen), chosen, &scope}); !settled)
            return settled;
        m_keyed_satisfied.push_back(container.str());
        return {};
    }

    expected<void, resolve_fold_error> settle(const composed_instance &instance)
    {
        const std::set<std::string> repeated = m_schema.repeated_container_paths();
        auto                        content  = m_composition.compose(instance, {repeated, m_keyed.unnamed()});
        if(!content)
            return unexpected(content.error());
        ordinal_compaction(content.value().collections).compact(content.value());
        m_building   = keyspace{};
        m_provenance = provenance{};
        lay_content(std::move(content).value(), m_building, m_provenance);
        return {};
    }

    // Without a named instance the stored values stay where the fold put them.
    expected<void, resolve_fold_error> lay_merged()
    {
        if(m_keyed.unnamed().empty())
            return {};
        const std::set<std::string> repeated = m_schema.repeated_container_paths();
        auto                        content  = m_composition.compose_merged({{}, {}, nullptr}, {repeated, m_keyed.unnamed()});
        if(!content)
            return unexpected(content.error());
        lay_content(std::move(content).value(), m_building, m_provenance);
        return {};
    }

    // An instance that is not selected is never composed, yet a collection of it that could not load is refused.
    expected<void, resolve_fold_error> check_merged(const sliced_container &sliced) const
    {
        if(!m_keyed.any_in_an_instance())
            return {};
        sweep_index swept(m_displaced);
        swept.open();
        for(const auto &[key, introduced] : m_ledger.strains())
        {
            const strain_scope_bounds scope = m_layer_rules.scope_of(sliced, key, introduced.first_rank);
            if(auto checked = m_composition.check_merged({own_prefix_of(sliced.container, key), key, &scope}, swept); !checked)
                return checked;
        }
        return {};
    }
};

}

#endif
