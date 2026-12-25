#ifndef HPP_GUARD_NUCLEUS_RESOLVE_SHARED_SLOTS_H
#define HPP_GUARD_NUCLEUS_RESOLVE_SHARED_SLOTS_H

#include "nucleus/resolve/written_ordinals.h"
#include "nucleus/resolve/replacement_index.h"

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/provenance.h"

#include <map>
#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string_view>

namespace nucleus {

// Beside instances of `keyed` that are named by ordinal, an override that names none is shared: it applies in each that holds the
// slot. A path without the ordinal of the instance is a shared path here. No container closes up beside such instances.
class shared_slots
{
    // The instances that hold a slot, by its ordinal.
    using holders = std::map<std::uint64_t, std::set<std::string>>;

public:
    shared_slots(const key_path &keyed, const provenance &origins)
            : m_keyed(keyed.str())
            , m_instances(instances_in(origins))
            , m_replaced()
            , m_containers()
    {
    }

    bool shares(const std::string &path) const { return !m_instances.empty() && path.starts_with(m_keyed) && path[m_keyed.size()] == key_path::separator; }

    // Only the slots of watched containers are kept.
    void watch(const std::string &container) { m_containers.try_emplace(container); }

    void read(const provenance &origins, const replacement_index &replaced)
    {
        if(m_containers.empty())
            return;
        for(auto at = origins.all().lower_bound(m_keyed + "["); at != origins.all().end() && names_ordinal(at->first); ++at)
            note(at->first);
        for(const auto &[unit, precedence] : replaced.all())
            if(names_ordinal(unit))
                m_replaced.replace(m_keyed + unit.substr(instance_end(unit)), precedence);
    }

    void note(const std::string &path)
    {
        if(m_containers.empty() || !names_ordinal(path))
            return;
        const std::string instance = path.substr(0, instance_end(path));
        const std::string shared   = m_keyed + path.substr(instance.size());
        for(std::size_t open = shared.find('['); open != std::string::npos; open = shared.find('[', open + 1))
        {
            const auto held = m_containers.find(std::string_view(shared).substr(0, open));
            const auto slot = key_path::ordinal_in_domain(std::string_view(shared).substr(open + 1, shared.find(']', open) - open - 1));
            if(held != m_containers.end() && slot)
                held->second[*slot].insert(instance);
        }
    }

    // The paths that a shared path has in the instances that hold the slot.
    std::vector<key_path> reached(const std::string &container, std::uint64_t ordinal, const key_path &shared) const
    {
        std::vector<key_path> paths;
        const holders        &slots = m_containers.find(container)->second;
        if(const auto held = slots.find(ordinal); held != slots.end())
            for(const std::string &instance : held->second)
                paths.push_back(key_path::parse(instance + shared.str().substr(m_keyed.size())).value());
        return paths;
    }

    // The paths that a shared path has in all instances.
    std::vector<std::string> in_every_instance(const std::string &shared) const
    {
        std::vector<std::string> paths;
        paths.reserve(m_instances.size());
        for(const std::string &instance : m_instances)
            paths.push_back(instance + shared.substr(m_keyed.size()));
        return paths;
    }

    std::size_t counted(const std::string &container) const { return m_containers.find(container)->second.size(); }

    // Whether some instance had what encloses the shared path replaced.
    bool replaced(const std::string &shared, std::size_t precedence) const { return !m_replaced.admits(shared, precedence); }

private:
    std::string                                 m_keyed;
    std::vector<std::string>                    m_instances;
    replacement_index                           m_replaced;
    std::map<std::string, holders, std::less<>> m_containers;

    bool names_ordinal(std::string_view path) const { return !m_keyed.empty() && path.starts_with(m_keyed) && path.substr(m_keyed.size()).starts_with('['); }

    std::vector<std::string> instances_in(const provenance &origins) const
    {
        std::vector<std::string> instances;
        for(auto at = origins.all().lower_bound(m_keyed + "["); at != origins.all().end() && names_ordinal(at->first); ++at)
            if(instances.empty() || !at->first.starts_with(instances.back()))
                instances.push_back(at->first.substr(0, instance_end(at->first)));
        return instances;
    }

    std::size_t instance_end(const std::string &path) const { return path.find(']', m_keyed.size()) + 1; }
};

}

#endif
