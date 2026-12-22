#ifndef HPP_GUARD_NUCLEUS_RESOLVE_KEYED_MERGE_STATE_H
#define HPP_GUARD_NUCLEUS_RESOLVE_KEYED_MERGE_STATE_H

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/provenance.h"
#include "nucleus/keyspace/canonical_path.h"

#include "nucleus/schema/schema.h"
#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/schema_group_rules.h"

#include <map>
#include <set>
#include <ranges>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <algorithm>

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

    // By the container path as written, key segment included.
    using parked_entries = std::map<std::string, std::vector<keyed_instance_entry>>;

    // By rank and ordinal.
    using identifiers = std::map<std::pair<std::size_t, std::size_t>, std::string>;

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

    void divert(const std::string &container, const std::string &canonical, bool names_instance, keyed_instance_entry &&entry)
    {
        std::vector<keyed_instance_entry> &entries = m_parked[container];
        if(entries.empty() && !names_instance)
            m_unnamed.insert(container);
        if(!names_instance && entry.suffix == field_of(canonical))
            m_identifiers[container].try_emplace({entry.source_rank, entry.source_ordinal}, entry.value);
        entries.push_back(std::move(entry));
    }

    const std::vector<keyed_instance_entry> &parked_in(const std::string &container) const { return m_parked.at(container); }

    std::ranges::subrange<parked_entries::const_iterator> parked_below(const std::string &prefix) const
    {
        const auto first = m_parked.lower_bound(prefix);
        return {first, std::find_if_not(first, m_parked.end(), [&prefix](const auto &each)
                                        { return each.first.starts_with(prefix); })};
    }

    bool any_in_an_instance() const { return m_parked.size() > m_unnamed.size(); }

    // The containers whose entries name no instance.
    const std::set<std::string> &unnamed() const { return m_unnamed; }

    // The identifier that the layer gives the element of that ordinal without naming an instance; null when it gives none.
    const std::string *unnamed_identifier(const std::string &container, std::size_t source_rank, std::size_t source_ordinal) const
    {
        const auto in = m_identifiers.find(container);
        if(in == m_identifiers.end())
            return nullptr;
        const auto at = in->second.find({source_rank, source_ordinal});
        return at == in->second.end() ? nullptr : &at->second;
    }

    // The container of `unnamed` whose element the path lies in, empty for any other path.
    std::string unnamed_around(const std::string &path) const
    {
        for(std::size_t bracket = path.find('['); bracket != std::string::npos; bracket = path.find('[', bracket + 1))
            if(m_unnamed.contains(path.substr(0, bracket)))
                return path.substr(0, bracket);
        return {};
    }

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
    std::map<std::string, identifiers> m_identifiers;
    std::set<std::string>              m_unnamed;
    parked_entries                     m_parked;
};

}

#endif
