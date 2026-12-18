#ifndef HPP_GUARD_NUCLEUS_RESOLVE_PREVIEW_CONTENT_H
#define HPP_GUARD_NUCLEUS_RESOLVE_PREVIEW_CONTENT_H

#include "nucleus/resolve/cli_ordinal.h"
#include "nucleus/resolve/displaced_values.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"
#include "nucleus/keyspace/canonical_path.h"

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
// to decide what the path holds.
struct preview_selection
{
    std::set<std::string>    paths;
    std::vector<std::string> ranges;
    std::set<std::size_t>    displaced;
    std::set<std::size_t>    swept;
};

struct preview_part
{
    keyspace         building;
    provenance       origins;
    displaced_values displaced;
};

// The folded content, indexed once per container, so that a preview lays what one instance reaches and nothing else.
class preview_content
{
    using positions = std::map<std::string, std::vector<std::size_t>>;

public:
    preview_content(const keyspace &building, const provenance &prov, const displaced_values &displaced)
            : m_building(building)
            , m_provenance(prov)
            , m_displaced(displaced)
    {
    }

    void open()
    {
        m_paths.clear();
        m_displaced_at.clear();
        m_displaced_in.clear();
        m_swept_in.clear();
        for(const key_path &path : m_building.paths())
            m_paths.push_back(path.str());
        for(std::size_t i = 0; i < m_displaced.all().size(); ++i)
        {
            m_displaced_at[m_displaced.all()[i].path.str()].push_back(i);
            m_displaced_in[m_displaced.all()[i].unit].push_back(i);
        }
        for(std::size_t i = 0; i < m_displaced.sweeps().size(); ++i)
            m_swept_in[m_displaced.sweeps()[i].unit.str()].push_back(i);
    }

    // A unit ends right before a separator or an ordinal bracket, as in the restoration.
    void lay(preview_selection &chosen, const std::string &path) const
    {
        if(!chosen.paths.insert(path).second)
            return;
        if(const auto at = m_displaced_at.find(path); at != m_displaced_at.end())
            chosen.displaced.insert(at->second.begin(), at->second.end());
        for(std::size_t end = 1; end <= path.size(); ++end)
            if(end == path.size() || path[end] == key_path::separator || path[end] == '[')
                lay_unit(chosen, path.substr(0, end));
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

    // The relay writes over what names no instance, and compacts a collection that it writes into as a whole. A keyed path
    // stays out: the selected load has none left when references resolve.
    preview_selection neighborhood(const schema_registry &schema, const cli_ordinal &overrides, const key_path &container, const std::string &key) const
    {
        preview_selection chosen;
        for(const std::string &own : lay_below(chosen, extended_path(container.str(), key) + key_path::separator))
        {
            const std::string unified = schema.canonical(own).unified;
            const std::size_t bracket = unified.find('[', container.str().size());
            lay(chosen, unified);
            if(bracket != std::string::npos && !preview_content::covers(chosen, unified.substr(0, bracket + 1)))
                lay_below(chosen, unified.substr(0, bracket + 1));
        }
        for(const std::string &instance : overrides.instances())
            if(schema.canonical(instance).key.empty())
                lay_below(chosen, instance);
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
    positions                m_displaced_in;
    positions                m_swept_in;

    // Another displaced value of the unit counts towards what replaced it, so its path is laid as well.
    void lay_unit(preview_selection &chosen, const std::string &unit) const
    {
        if(const auto in = m_swept_in.find(unit); in != m_swept_in.end())
            chosen.swept.insert(in->second.begin(), in->second.end());
        const auto in = m_displaced_in.find(unit);
        if(in == m_displaced_in.end())
            return;
        std::vector<std::string> siblings;
        for(const std::size_t i : in->second)
            if(chosen.displaced.insert(i).second)
                siblings.push_back(m_displaced.all()[i].path.str());
        for(const std::string &path : siblings)
            lay(chosen, path);
    }
};

}

#endif
