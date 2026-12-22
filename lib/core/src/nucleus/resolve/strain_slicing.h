#ifndef HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_SLICING_H
#define HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_SLICING_H

#include "nucleus/resolve/cli_ordinal.h"
#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/strain_ledger.h"
#include "nucleus/resolve/repeated_sweep.h"
#include "nucleus/resolve/strain_preview.h"
#include "nucleus/resolve/container_marks.h"
#include "nucleus/resolve/displaced_values.h"
#include "nucleus/resolve/strain_selection.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/strain_extraction.h"
#include "nucleus/resolve/strain_layer_rules.h"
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

#include <string>
#include <vector>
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
                   const displaced_values                &displaced,
                   const cli_ordinal                     &overrides,
                   const tree_tokenizer_registry         &tree_tokenizer,
                   const substitution_budget             &budget,
                   const container_marks                 &marks,
                   const strain_ledger                   &ledger)
            : m_ledger(ledger)
            , m_schema(schema)
            , m_keyed_satisfied(keyed_satisfied)
            , m_preview(building, prov, schema, marks, keyed, displaced, overrides, tree_tokenizer, budget)
            , m_selection(building, schema)
            , m_extraction(building, prov, schema, sweep, keyed, displaced)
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
    const strain_ledger      &m_ledger;
    const schema_registry    &m_schema;
    std::vector<std::string> &m_keyed_satisfied;
    strain_preview            m_preview;
    strain_selection          m_selection;
    strain_extraction         m_extraction;
    strain_layer_rules        m_layer_rules;
    strain_unique_fields      m_unique;

    expected<void, resolve_fold_error>
    slice_container(const schema_element             &el,
                    const std::optional<std::string> &selection,
                    strain_scope_policy               policy)
    {
        const key_path container = el.container();
        const auto     selected  = m_selection.select(container, m_ledger, selection);
        if(!selected)
            return unexpected(selected.error());
        if(selected.value().chosen.empty())
            return {};
        return apply_strain(container, el.declared_path().str(),
                            selected.value(), policy);
    }

    expected<void, resolve_fold_error>
    apply_strain(const key_path &container, std::string_view identity_path,
                 const strain_selection::chosen_strain &selected,
                 strain_scope_policy                    policy)
    {
        const strain_buckets &strains = selected.strains;
        const std::string    &chosen  = selected.chosen;
        if(auto reopened = m_layer_rules.check_reopen(container, m_ledger); !reopened)
            return reopened;
        const sliced_container sliced{container, identity_path, strains, m_ledger, policy};
        if(auto unique = m_unique.check(sliced); !unique)
            return unique;
        const strain_scope_bounds scope = m_layer_rules.scope_of(sliced, chosen, selected.defining_layer);
        m_extraction.isolate(container, strains, chosen, scope);
        if(auto relayed = m_extraction.relay(container, chosen, scope); !relayed)
            return relayed;
        m_keyed_satisfied.push_back(container.str());
        return {};
    }
};

}

#endif
