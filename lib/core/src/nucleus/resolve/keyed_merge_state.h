#ifndef HPP_GUARD_NUCLEUS_RESOLVE_KEYED_MERGE_STATE_H
#define HPP_GUARD_NUCLEUS_RESOLVE_KEYED_MERGE_STATE_H

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/provenance.h"
#include "nucleus/keyspace/canonical_path.h"

#include "nucleus/schema/schema.h"
#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/schema_group_rules.h"

#include <map>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>

namespace nucleus {

class keyed_merge_state
{
public:
    // source_rank and source_ordinal together identify the instance the leaf belongs to.
    struct keyed_instance_entry
    {
        std::size_t source_rank;
        std::size_t source_ordinal;
        std::string suffix;
        std::string value;
        origin      prov;
    };

    void build(const schema_registry &schema)
    {
        for(const schema_element &el : schema.elements())
        {
            if(!el.repeated || el.merge == merge_mode::replace_by_ordinal)
                continue;
            const std::string cpath = el.declared_path().str();
            const std::string field = merge_key_field(schema.identity_groups(), cpath);
            if(field.empty())
                continue;
            m_keyed_modes[cpath]  = el.merge;
            m_keyed_fields[cpath] = field;
        }
    }

    bool any_declared() const { return !m_keyed_modes.empty(); }

    bool declares(const std::string &canonical) const { return m_keyed_modes.contains(canonical); }

    merge_mode mode_of(const std::string &canonical) const { return m_keyed_modes.at(canonical); }

    const std::string &field_of(const std::string &canonical) const { return m_keyed_fields.at(canonical); }

    const std::string &canonical_of_actual(const std::string &actual) const { return m_actual_to_canonical.at(actual); }

    std::map<std::string, std::vector<keyed_instance_entry>> &accumulator() { return m_keyed_accumulator; }

    void divert(const std::string &actual_container, const std::string &canonical,
                keyed_instance_entry &&entry)
    {
        m_actual_to_canonical[actual_container] = canonical;
        m_keyed_accumulator[actual_container].push_back(std::move(entry));
    }

    // Such a collection is finalized across layers by the keyed merge, so the slice relays it
    // verbatim and never rank-prunes it.
    bool under_keyed_merge(const std::string &canonical_path) const { return collection_of(canonical_path) != nullptr; }

    // The declared path of the merged collection that holds `declared`; null outside every such collection. A prefix sorts before
    // what it starts, so the first match is the shortest.
    const std::string *collection_of(const std::string &declared) const
    {
        for(const auto &[collection, _] : m_keyed_modes)
            if(declared == collection || declared.starts_with(collection + key_path::separator))
                return &collection;
        return nullptr;
    }

    // An instance of a merged collection is new by its identifier, not by its ordinal, so the entry `written` names one only when it
    // gives the identifier; the result is empty for any other field.
    std::string introduced_instance(const std::string &collection, const std::string &declared, const std::string &written, const std::string &value) const
    {
        const std::string &field = field_of(collection);
        if(declared != extended_path(collection, field))
            return {};
        const std::string instance = written.substr(0, written.size() - field.size() - 1);
        return instance.substr(0, instance.find('[', instance.rfind(key_path::separator))) + "=" + value;
    }

private:
    // The two maps carry the same key set: a keyed mode without a covering identity group is refused when the space is built.
    std::map<std::string, merge_mode>  m_keyed_modes;
    std::map<std::string, std::string> m_keyed_fields;
    // Keyed by the actual container path, whose strain-key segments the slice has not yet stripped.
    std::map<std::string, std::vector<keyed_instance_entry>> m_keyed_accumulator;
    std::map<std::string, std::string>                       m_actual_to_canonical;
};

}

#endif
