#ifndef HPP_GUARD_NUCLEUS_RESOLVE_KEYED_COMPOSITION_H
#define HPP_GUARD_NUCLEUS_RESOLVE_KEYED_COMPOSITION_H

#include "nucleus/resolve/sweep_index.h"
#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/strain_ledger.h"
#include "nucleus/resolve/composed_content.h"
#include "nucleus/resolve/displaced_values.h"
#include "nucleus/resolve/content_admission.h"
#include "nucleus/resolve/keyed_merge_rules.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/replacement_index.h"
#include "nucleus/resolve/two_form_elements.h"

#include "nucleus/expected.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/canonical_path.h"

#include "nucleus/schema/schema.h"
#include "nucleus/schema/schema_registry.h"

#include <map>
#include <set>
#include <string>
#include <vector>
#include <cstddef>

namespace nucleus {

// Merges the parked elements of an instance with those that name no instance. The scope and the replacements judge each entry as
// they judge a stored value, and only what they leave is compared by identifier.
class keyed_composition
{
    struct collection
    {
        std::string                                   declared;
        bool                                          holds_own;
        std::vector<keyed_merge_rules::weighed_entry> entries;
    };

    using collections = std::map<std::string, collection>;
    using elements    = keyed_merge_rules::elements;
    using survivors   = std::vector<keyed_merge_rules::merged_instance *>;

public:
    keyed_composition(const schema_registry &schema, const keyed_merge_state &keyed, const strain_ledger &ledger)
            : m_keyed(keyed)
            , m_admission(schema, ledger)
            , m_forms(schema, keyed, ledger)
    {
    }

    expected<void, resolve_fold_error> compose(const composed_instance &instance, const content_reach &reach, composed_content &content) const
    {
        collections found = own_collections(instance, content.replaced);
        for(const std::string &container : reach.unnamed)
            gather(instance, container, m_keyed.parked_in(container), content.replaced, found);
        for(const auto &[container, each] : found)
        {
            if(each.holds_own)
                note_collections(content, reach.repeated, each.declared);
            if(auto laid = lay(instance, container, each, content); !laid)
                return laid;
        }
        return {};
    }

    // Finds what makes the instance's own collections unloadable, without composing it.
    expected<void, resolve_fold_error> check(const composed_instance &instance, const sweep_index &swept) const
    {
        displaced_values around;
        for(const std::size_t i : sweeps_around(instance, swept))
            around.keep(swept.at(i));
        for(const auto &[container, each] : own_collections(instance, m_admission.replacements(instance, around)))
        {
            elements grouped = keyed_merge_rules::group_by_instance(each.entries, m_keyed.field_of(each.declared));
            m_forms.identify(instance, container, grouped);
            if(auto merged = merge(each, grouped); !merged)
                return unexpected(merged.error());
        }
        return {};
    }

private:
    const keyed_merge_state &m_keyed;
    content_admission        m_admission;
    two_form_elements        m_forms;

    collections own_collections(const composed_instance &instance, const replacement_index &replaced) const
    {
        collections found;
        if(!instance.own_prefix.empty())
            for(const auto &[container, entries] : m_keyed.parked_below(instance.own_prefix))
                gather(instance, container, entries, replaced, found);
        return found;
    }

    std::set<std::size_t> sweeps_around(const composed_instance &instance, const sweep_index &swept) const
    {
        std::set<std::size_t> around;
        if(!swept.empty())
            for(const auto &[container, _] : m_keyed.parked_below(instance.own_prefix))
            {
                swept.around(container, around);
                if(const auto at = m_admission.site(instance, container))
                    swept.around(at->unified, around);
            }
        return around;
    }

    void gather(const composed_instance &instance, const std::string &container, const std::vector<keyed_merge_state::keyed_instance_entry> &entries,
                const replacement_index &replaced, collections &found) const
    {
        const auto at = m_admission.site(instance, container);
        if(!at)
            return;
        collection &into = found.try_emplace(at->unified, collection{at->declared, false, {}}).first->second;
        for(const keyed_merge_state::keyed_instance_entry &entry : entries)
        {
            if(!content_admission::admits(instance, at->own, entry.source_rank, entry.prov.inheritance_layer.has_value()))
                continue;
            into.holds_own               = into.holds_own || at->own;
            const std::size_t precedence = m_admission.precedence(instance, at->own, entry.source_rank);
            if(replaced.admits(at->unified, precedence))
                into.entries.push_back({precedence, at->own, entry});
        }
    }

    expected<survivors, resolve_fold_error> merge(const collection &each, elements &grouped) const
    {
        const std::string &field   = m_keyed.field_of(each.declared);
        const survivors    ordered = keyed_merge_rules::ordered_instances(grouped);
        if(auto keyed = keyed_merge_rules::require_merge_key(ordered, each.declared, field); !keyed)
            return unexpected(keyed.error());
        return m_keyed.mode_of(each.declared) == merge_mode::unite ? keyed_merge_rules::united_survivors(ordered, each.declared, field)
                                                                   : keyed_merge_rules::replaced_survivors(ordered, each.declared, field);
    }

    expected<void, resolve_fold_error> lay(const composed_instance &instance, const std::string &container, const collection &each, composed_content &content) const
    {
        elements grouped = keyed_merge_rules::group_by_instance(each.entries, m_keyed.field_of(each.declared));
        if(auto one = m_forms.require_one_form(instance, container, each.declared, grouped); !one)
            return one;
        const auto merged = merge(each, grouped);
        if(!merged)
            return unexpected(two_form_elements::earliest(grouped, merged.error()));
        if(auto kept = two_form_elements::require_kept(container, grouped, merged.value(), content); !kept)
            return kept;
        for(std::size_t next = 0; const keyed_merge_rules::merged_instance *element : merged.value())
        {
            const std::string unit = container + "[" + std::to_string(next++) + "]";
            content.replaced.replace(unit, element->precedence);
            for(const keyed_merge_rules::weighed_entry &leaf : element->leaves)
            {
                const keyed_merge_state::keyed_instance_entry &entry = leaf.parked;
                content.values.insert_or_assign(entry.suffix.empty() ? unit : extended_path(unit, entry.suffix),
                                                held_value{value::owned(entry.value), entry.prov, element->precedence, leaf.own});
            }
        }
        return {};
    }
};

}

#endif
