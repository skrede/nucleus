#ifndef HPP_GUARD_NUCLEUS_RESOLVE_UNSELECTED_INSTANCES_H
#define HPP_GUARD_NUCLEUS_RESOLVE_UNSELECTED_INSTANCES_H

#include "nucleus/resolve/stated_keys.h"
#include "nucleus/resolve/sweep_index.h"
#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/strain_ledger.h"
#include "nucleus/resolve/strain_preview.h"
#include "nucleus/resolve/displaced_values.h"
#include "nucleus/resolve/content_admission.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/strain_layer_rules.h"
#include "nucleus/resolve/content_composition.h"
#include "nucleus/resolve/strain_scope_bounds.h"

#include "nucleus/expected.h"

#include <string>
#include <vector>
#include <utility>

namespace nucleus {

// What a load asks of the instances that it does not select, which are never composed.
class unselected_instances
{
public:
    unselected_instances(const strain_ledger &ledger, const keyed_merge_state &keyed, const displaced_values &displaced, const strain_layer_rules &layer_rules,
                         const content_composition &composition, strain_preview &preview)
            : m_ledger(ledger)
            , m_keyed(keyed)
            , m_displaced(displaced)
            , m_layer_rules(layer_rules)
            , m_composition(composition)
            , m_preview(preview)
    {
    }

    // A collection of one that could not load is refused.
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

    // A document that the scope keeps out of the chosen instance counts for another one only if its key names that one there.
    void judge_kept_out(const sliced_container &sliced, stated_keys &stated, const std::string &chosen)
    {
        bool opened = false;
        for(const auto &[key, introduced] : m_ledger.strains())
        {
            if(key == chosen || !stated.any_undecided(key))
                continue;
            const strain_scope_bounds     scope     = m_layer_rules.scope_of(sliced, key, introduced.first_rank);
            const std::vector<stated_key> undecided = stated.undecided(key, scope);
            if(undecided.empty())
                continue;
            if(!std::exchange(opened, true))
                m_preview.open();
            stated.decide(key, m_preview.naming_others(sliced, key, scope, undecided));
        }
        if(opened)
            m_preview.close();
    }

private:
    const strain_ledger       &m_ledger;
    const keyed_merge_state   &m_keyed;
    const displaced_values    &m_displaced;
    const strain_layer_rules  &m_layer_rules;
    const content_composition &m_composition;
    strain_preview            &m_preview;
};

}

#endif
