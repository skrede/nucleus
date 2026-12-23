#ifndef HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_SLICING_H
#define HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_SLICING_H

#include "nucleus/resolve/cli_ordinal.h"
#include "nucleus/resolve/stated_keys.h"
#include "nucleus/resolve/sweep_index.h"
#include "nucleus/resolve/instance_name.h"
#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/strain_ledger.h"
#include "nucleus/resolve/strain_preview.h"
#include "nucleus/resolve/container_marks.h"
#include "nucleus/resolve/leaf_list_forms.h"
#include "nucleus/resolve/settled_content.h"
#include "nucleus/resolve/displaced_values.h"
#include "nucleus/resolve/strain_selection.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/content_admission.h"
#include "nucleus/resolve/strain_layer_rules.h"
#include "nucleus/resolve/content_composition.h"
#include "nucleus/resolve/strain_scope_bounds.h"
#include "nucleus/resolve/strain_unique_fields.h"
#include "nucleus/resolve/template_inheritance.h"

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
    strain_slicing(keyspace &building, provenance &prov, const schema_registry &schema, const keyed_merge_state &keyed,
                   const std::vector<ranked_disposition> &dispositions, std::vector<std::string> &keyed_satisfied,
                   const displaced_values &displaced, const cli_ordinal &overrides, const tree_tokenizer_registry &tree_tokenizer,
                   const substitution_budget &budget, const container_marks &marks, const strain_ledger &ledger, const leaf_list_forms &lists)
            : m_building(building)
            , m_provenance(prov)
            , m_ledger(ledger)
            , m_lists(lists)
            , m_schema(schema)
            , m_keyed(keyed)
            , m_overrides(overrides)
            , m_displaced(displaced)
            , m_keyed_satisfied(keyed_satisfied)
            , m_composition(building, prov, schema, keyed, displaced, ledger)
            , m_preview(building, prov, schema, marks, keyed, ledger, displaced, overrides, tree_tokenizer, budget, lists)
            , m_selection(schema)
            , m_layer_rules(prov, dispositions)
            , m_unique(building, schema, m_layer_rules, m_preview)
            , m_settled(building, prov, schema, keyed, lists, overrides)
            , m_name(building, schema, tree_tokenizer)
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
        m_layer_rules.open();
        if(m_ledger.strains().empty())
        {
            if(auto settled = settle_unselected(); !settled)
                return settled;
            m_settled.close_lists();
        }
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

    const settled_content &settled() const { return m_settled; }

    instance_name &name() { return m_name; }

private:
    const keyspace           &m_building;
    const provenance         &m_provenance;
    const strain_ledger      &m_ledger;
    const leaf_list_forms    &m_lists;
    const schema_registry    &m_schema;
    const keyed_merge_state  &m_keyed;
    const cli_ordinal        &m_overrides;
    const displaced_values   &m_displaced;
    std::vector<std::string> &m_keyed_satisfied;
    content_composition       m_composition;
    strain_preview            m_preview;
    strain_selection          m_selection;
    strain_layer_rules        m_layer_rules;
    strain_unique_fields      m_unique;
    settled_content           m_settled;
    instance_name             m_name;

    // Without inheritance only a collection merged by key moves, and only an override asks what replaced the stored values.
    expected<void, resolve_fold_error> settle_unselected()
    {
        template_inheritance inheritance(m_building, m_provenance, m_schema, m_keyed, m_displaced, m_ledger, m_lists);
        if(inheritance.applies())
            return m_settled.settle_inherited(m_composition, inheritance);
        if(m_keyed.unnamed().empty() && !m_overrides.any_parked())
            return {};
        return m_settled.settle_merged(m_composition, m_keyed.unnamed());
    }

    expected<void, resolve_fold_error>
    slice_container(const schema_element             &el,
                    const std::optional<std::string> &selection,
                    strain_scope_policy               policy)
    {
        const key_path         container     = el.container();
        const std::string      identity_path = el.declared_path().str();
        const stated_keys      stated(m_building, m_provenance, m_displaced, el.declared_path());
        const sliced_container sliced{container, identity_path, m_ledger, stated, policy};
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
        const strain_scope_bounds scope = m_layer_rules.scope_of(sliced, chosen, selected.defining_layer);
        if(auto named = sliced.stated.require_selected(chosen, scope); !named)
            return named;
        if(auto unique = m_unique.check(sliced); !unique)
            return unique;
        if(auto settled = m_settled.settle(m_composition, {own_prefix_of(container, chosen), chosen, &scope}); !settled)
            return settled;
        m_name.select(key_path::parse(sliced.identity_path).value(), chosen, m_settled.wrote_key(), sliced.stated.open_keys(chosen, scope));
        m_keyed_satisfied.push_back(container.str());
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
