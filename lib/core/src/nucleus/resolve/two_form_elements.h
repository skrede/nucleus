#ifndef HPP_GUARD_NUCLEUS_RESOLVE_TWO_FORM_ELEMENTS_H
#define HPP_GUARD_NUCLEUS_RESOLVE_TWO_FORM_ELEMENTS_H

#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/strain_ledger.h"
#include "nucleus/resolve/content_admission.h"
#include "nucleus/resolve/keyed_merge_rules.h"
#include "nucleus/resolve/keyed_merge_state.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"

#include "nucleus/keyspace/provenance.h"
#include "nucleus/keyspace/canonical_path.h"

#include "nucleus/schema/schema_registry.h"

#include <map>
#include <string>
#include <utility>
#include <optional>
#include <algorithm>

namespace nucleus {

// One flat layer may give an element partly through the instance and partly without naming it. The parts are one element.
class two_form_elements
{
    using elements = keyed_merge_rules::elements;

public:
    two_form_elements(const schema_registry &schema, const keyed_merge_state &keyed, const strain_ledger &ledger)
            : m_schema(schema)
            , m_keyed(keyed)
            , m_admission(schema, ledger)
    {
    }

    // Takes a missing identifier from the part that names no instance. In a document that part is inherited, an element of its own.
    void identify(const composed_instance &instance, const std::string &container, elements &grouped) const
    {
        for(auto &[at, element] : grouped)
        {
            const origin &source = element.leaves.front().get().parked.get().prov;
            if(element.has_key || m_admission.precedence(instance, false, source.rank) != element.precedence)
                continue;
            if(const std::string *identifier = m_keyed.unnamed_identifier(container, source.rank, at.second))
            {
                element.key     = *identifier;
                element.has_key = true;
                element.prov    = source;
            }
        }
    }

    // A leaf list is only noted in its element, since a higher layer may still replace either.
    expected<void, resolve_fold_error> require_one_form(const composed_instance &instance, const std::string &container, const std::string &declared, elements &grouped) const
    {
        for(auto &[at, element] : grouped)
        {
            const auto differs = [&element](const keyed_merge_rules::weighed_entry &leaf)
            { return leaf.own != element.leaves.front().get().own; };
            if(std::ranges::none_of(element.leaves, differs))
                continue;
            if(auto one = judge(instance, container + "[" + std::to_string(at.second) + "]", declared, element); !one)
                return unexpected(earliest(grouped, std::move(one).error()));
        }
        return {};
    }

    // Where the load fails anyway, a list given twice before that is what it reports.
    static error earliest(const elements &grouped, error later)
    {
        for(const auto &[_, element] : grouped)
            if(!element.twice.empty())
                return element.twice.front().refusal;
        return later;
    }

private:
    const schema_registry   &m_schema;
    const keyed_merge_state &m_keyed;
    content_admission        m_admission;

    // Passes over a container's mark.
    expected<void, resolve_fold_error> judge(const composed_instance &instance, const std::string &unit, const std::string &declared, keyed_merge_rules::merged_instance &element) const
    {
        std::map<std::string, std::optional<bool>> forms;
        for(const keyed_merge_rules::weighed_entry &leaf : element.leaves)
        {
            const std::string   &suffix = leaf.parked.get().suffix;
            const bool           listed = suffix.ends_with(']');
            const std::string    inside = listed ? suffix.substr(0, suffix.rfind('[')) : suffix;
            std::optional<bool> &own    = forms.try_emplace(inside, leaf.own).first->second;
            if(!own || *own == leaf.own || m_schema.is_container(m_schema.canonical(extended_path(declared, suffix)).declared))
                continue;
            error refusal = given_in_both_forms(instance, leaf.parked.get().prov.layer, extended_path(unit, inside));
            if(!listed)
                return unexpected(std::move(refusal));
            own.reset();
            element.twice.push_back({inside, element.precedence, std::move(refusal)});
        }
        return {};
    }
};

}

#endif
