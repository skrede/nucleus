#ifndef HPP_GUARD_NUCLEUS_RESOLVE_TEMPLATE_INHERITANCE_H
#define HPP_GUARD_NUCLEUS_RESOLVE_TEMPLATE_INHERITANCE_H

#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/strain_ledger.h"
#include "nucleus/resolve/leaf_list_forms.h"
#include "nucleus/resolve/composed_content.h"
#include "nucleus/resolve/displaced_values.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/replacement_index.h"
#include "nucleus/resolve/ordinal_compaction.h"
#include "nucleus/resolve/content_composition.h"

#include "nucleus/expected.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"

#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/schema_containers.h"

#include <map>
#include <set>
#include <string>
#include <vector>
#include <cstddef>

namespace nucleus {

// Lays the content that names no instance into every instance that the load names by ordinal. Without a scope a displaced value never
// loads again, so the sweeps alone tell what an instance or the template replaced.
class template_inheritance
{
    struct part
    {
        keyspace         building;
        provenance       origins;
        displaced_values displaced;
    };

public:
    template_inheritance(const keyspace &building, const provenance &prov, const schema_registry &schema, const keyed_merge_state &keyed,
                         const displaced_values &displaced, const strain_ledger &ledger, const leaf_list_forms &lists)
            : m_building(building)
            , m_provenance(prov)
            , m_schema(schema)
            , m_keyed(keyed)
            , m_displaced(displaced)
            , m_ledger(ledger)
            , m_lists(lists)
            , m_container(primary_keyed_container(schema.elements()).str())
    {
    }

    // Whether the load holds both an instance named by ordinal and content that names none.
    bool applies() const { return !m_container.empty() && any_below(m_container + "[") && any_below(m_container + key_path::separator); }

    // Whether the path lies in one of the instances or in what names none.
    bool covers(const std::string &path) const
    {
        const std::size_t end = m_container.size();
        return path.size() > end && path.starts_with(m_container) && (path[end] == key_path::separator || path[end] == '[');
    }

    expected<composed_content, resolve_fold_error> compose()
    {
        split(m_container + key_path::separator);
        split(m_container + "[");
        split_sweeps();
        const std::set<std::string> containers;
        composed_content            content;
        for(auto &[instance, held] : m_instances)
        {
            inherit(held);
            const content_composition composition(held.building, held.origins, m_schema, m_keyed, held.displaced, m_ledger);
            auto                      composed = composition.compose({instance + key_path::separator, {}, nullptr}, {containers, m_merged, m_lists.indexed_leaves()});
            if(!composed)
                return composed;
            ordinal_compaction(composed.value().collections).compact(composed.value());
            content.values.merge(composed.value().values);
            for(const auto &[unit, precedence] : composed.value().replaced.all())
                content.replaced.replace(unit, precedence);
        }
        return content;
    }

private:
    const keyspace             &m_building;
    const provenance           &m_provenance;
    const schema_registry      &m_schema;
    const keyed_merge_state    &m_keyed;
    const displaced_values     &m_displaced;
    const strain_ledger        &m_ledger;
    const leaf_list_forms      &m_lists;
    std::string                 m_container;
    part                        m_template;
    std::set<std::string>       m_merged;
    std::map<std::string, part> m_instances;

    bool any_below(const std::string &prefix) const
    {
        const auto first = m_provenance.all().lower_bound(prefix);
        return (first != m_provenance.all().end() && first->first.starts_with(prefix)) || !m_keyed.parked_below(prefix).empty();
    }

    part &part_of(const std::string &path)
    {
        if(path[m_container.size()] == key_path::separator)
            return m_template;
        return m_instances[path.substr(0, path.find(']', m_container.size()) + 1)];
    }

    void split(const std::string &prefix)
    {
        const auto &origins = m_provenance.all();
        for(auto at = origins.lower_bound(prefix); at != origins.end() && at->first.starts_with(prefix); ++at)
            keep(part_of(at->first), at->first, m_building, at->second);
        for(const auto &[collection, _] : m_keyed.parked_below(prefix))
            if(&part_of(collection) == &m_template)
                m_merged.insert(collection);
    }

    static void keep(part &into, const std::string &path, const keyspace &from, const origin &recorded)
    {
        const auto parsed = key_path::parse(path);
        if(const value *held = from.find(parsed.value()))
        {
            into.building.set(parsed.value(), *held);
            into.origins.record(path, recorded);
        }
    }

    // A sweep inside a unit that a later layer replaced says nothing more, and every instance would carry it.
    void split_sweeps()
    {
        replacement_index latest;
        for(const swept_unit &swept : m_displaced.sweeps())
            latest.replace(swept.unit.str(), swept.swept_by);
        for(const swept_unit &swept : m_displaced.sweeps())
            if(const std::string unit = swept.unit.str(); covers(unit) && latest.admits(unit, swept.swept_by))
                part_of(unit).displaced.keep(swept);
    }

    void inherit(part &held) const
    {
        for(const auto &[path, recorded] : m_template.origins.all())
            keep(held, path, m_template.building, recorded);
        for(const swept_unit &swept : m_template.displaced.sweeps())
            held.displaced.keep(swept);
    }
};

}

#endif
