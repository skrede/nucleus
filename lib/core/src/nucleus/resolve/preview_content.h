#ifndef HPP_GUARD_NUCLEUS_RESOLVE_PREVIEW_CONTENT_H
#define HPP_GUARD_NUCLEUS_RESOLVE_PREVIEW_CONTENT_H

#include "nucleus/resolve/sweep_index.h"
#include "nucleus/resolve/override_index.h"
#include "nucleus/resolve/displaced_values.h"
#include "nucleus/resolve/content_admission.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/replacement_index.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"

#include "nucleus/schema/schema_registry.h"

#include <map>
#include <set>
#include <string>
#include <vector>
#include <cassert>
#include <cstddef>
#include <algorithm>

namespace nucleus {

// A path is laid with every displaced version of it and with what replaced the units around it, which is all the scope reads
// to decide what the path holds. `merged` holds the containers merged by key that name no instance and are composed with it.
struct preview_selection
{
    std::set<std::string>    paths;
    std::vector<std::string> ranges;
    std::set<std::size_t>    displaced;
    std::set<std::size_t>    swept;
    std::set<std::string>    merged;
};

struct preview_part
{
    keyspace          building;
    provenance        origins;
    displaced_values  displaced;
    replacement_index replaced;
};

// The folded content, indexed once per container, so that a preview lays what one instance reaches and nothing else.
class preview_content
{
    using positions = std::map<std::string, std::vector<std::size_t>>;

public:
    preview_content(const keyspace &building, const provenance &prov, const displaced_values &displaced, const keyed_merge_state &keyed,
                    const override_index &overrides)
            : m_building(building)
            , m_provenance(prov)
            , m_displaced(displaced)
            , m_sweeps(displaced)
            , m_keyed(keyed)
            , m_overrides(overrides)
    {
    }

    void open()
    {
        m_paths.clear();
        m_displaced_at.clear();
        for(const key_path &path : m_building.paths())
            m_paths.push_back(path.str());
        for(std::size_t i = 0; i < m_displaced.all().size(); ++i)
            m_displaced_at[m_displaced.all()[i].path.str()].push_back(i);
        m_sweeps.open();
    }

    bool displaced(const std::string &path) const { return m_displaced_at.contains(path); }

    // Whether any layer wrote the path.
    bool written(const key_path &path) const { return m_building.contains(path) || displaced(path.str()); }

    void lay(preview_selection &chosen, const std::string &path) const
    {
        if(!chosen.paths.insert(path).second)
            return;
        if(const auto at = m_displaced_at.find(path); at != m_displaced_at.end())
            chosen.displaced.insert(at->second.begin(), at->second.end());
        m_sweeps.around(path, chosen.swept);
    }

    std::vector<std::string> lay_below(preview_selection &chosen, const std::string &prefix) const
    {
        chosen.ranges.push_back(prefix);
        std::vector<std::string> below;
        for(auto at = std::ranges::lower_bound(m_paths, prefix); at != m_paths.end() && at->starts_with(prefix); ++at)
            below.push_back(*at);
        for(auto at = m_displaced_at.lower_bound(prefix); at != m_displaced_at.end() && at->first.starts_with(prefix); ++at)
            below.push_back(at->first);
        for(const std::string &path : below)
            lay(chosen, path);
        return below;
    }

    // Composing an instance weighs its own content against what names no instance, and closes up a collection that it writes into as
    // a whole. A keyed path stays out: the selected load has none left when references resolve.
    preview_selection neighborhood(const schema_registry &schema, const key_path &container, const std::string &key) const
    {
        preview_selection chosen;
        const std::string own_prefix = own_prefix_of(container, key);
        for(const std::string &own : lay_below(chosen, own_prefix))
            lay_unified(chosen, container, schema.canonical(own).unified);
        for(const auto &[own, _] : m_keyed.parked_below(own_prefix))
        {
            lay(chosen, own);
            lay_unified(chosen, container, schema.canonical(own).unified + "[");
        }
        choose_merged(chosen);
        return chosen;
    }

    // Everything below the prefix, for a part that composes only as a whole.
    preview_selection whole(const std::string &prefix) const
    {
        preview_selection chosen;
        lay_below(chosen, prefix);
        choose_merged(chosen);
        return chosen;
    }

    static bool covers(const preview_selection &chosen, const std::string &path)
    {
        return chosen.paths.contains(path) || std::ranges::any_of(chosen.ranges, [&path](const std::string &prefix)
                                                                  { return path.starts_with(prefix); });
    }

    preview_part laid(const preview_selection &chosen) const
    {
        preview_part part;
        for(const std::string &path : chosen.paths)
        {
            const auto   parsed = key_path::parse(path);
            const value *held   = parsed ? m_building.find(parsed.value()) : nullptr;
            if(held != nullptr)
            {
                const origin *recorded = m_provenance.of(path);
                assert(recorded != nullptr && "a stored path without provenance");
                part.building.set(parsed.value(), *held);
                part.origins.record(path, *recorded);
            }
        }
        for(const std::size_t i : chosen.displaced)
            part.displaced.keep(m_displaced.all()[i]);
        for(const std::size_t i : chosen.swept)
            part.displaced.keep(m_displaced.sweeps()[i]);
        return part;
    }

private:
    const keyspace          &m_building;
    const provenance        &m_provenance;
    const displaced_values  &m_displaced;
    std::vector<std::string> m_paths;
    positions                m_displaced_at;
    sweep_index              m_sweeps;
    const keyed_merge_state &m_keyed;
    const override_index    &m_overrides;

    void lay_unified(preview_selection &chosen, const key_path &container, const std::string &unified) const
    {
        const std::size_t bracket = unified.find('[', container.str().size());
        if(bracket != std::string::npos && !preview_content::covers(chosen, unified.substr(0, bracket + 1)))
            lay_below(chosen, unified.substr(0, bracket + 1));
        lay(chosen, unified);
    }

    void choose_merged(preview_selection &chosen) const
    {
        for(const std::string &prefix : chosen.ranges)
        {
            if(prefix.ends_with('[') && m_keyed.unnamed().contains(prefix.substr(0, prefix.size() - 1)))
                chosen.merged.insert(prefix.substr(0, prefix.size() - 1));
            for(auto at = m_keyed.unnamed().lower_bound(prefix); at != m_keyed.unnamed().end() && at->starts_with(prefix); ++at)
                chosen.merged.insert(*at);
        }
        for(const std::string &container : chosen.merged)
            lay(chosen, container);
        for(const std::string &prefix : chosen.ranges)
            for(const std::string &instance : m_overrides.addressed_below(prefix))
                m_sweeps.around(instance, chosen.swept);
    }
};

}

#endif
