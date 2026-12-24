#ifndef HPP_GUARD_NUCLEUS_RESOLVE_ORDINAL_COMPACTION_H
#define HPP_GUARD_NUCLEUS_RESOLVE_ORDINAL_COMPACTION_H

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"
#include "nucleus/keyspace/canonical_path.h"

#include <map>
#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <algorithm>
#include <functional>
#include <string_view>

namespace nucleus {

// Renumbers the instances of the named declared collections, or the elements of the named leaf lists, from zero, in their order.
// Every ordinal is read as it was written, so moving an outer instance never invalidates an inner one.
class ordinal_compaction
{
    // The positions of the two brackets around an ordinal.
    struct slot
    {
        std::size_t open;
        std::size_t close;
    };

    struct moved_value
    {
        key_path    from;
        std::string to;
        value       held;
        origin      recorded;
    };

public:
    explicit ordinal_compaction(const std::set<std::string> &collections)
            : m_collections(collections)
    {
    }

    // Every value leaves its old place before one takes a new place, so no value is overwritten that still has to move.
    void close(keyspace &building, provenance &prov)
    {
        if(m_collections.empty())
            return;
        assign(prov);
        std::vector<moved_value> moved;
        for(const auto &[path, recorded] : prov.all())
            if(std::string target = renumbered(path); target != path)
            {
                key_path from = key_path::parse(path).value();
                value    held = *building.find(from);
                moved.push_back({std::move(from), std::move(target), std::move(held), recorded});
            }
        for(const moved_value &each : moved)
        {
            building.remove(each.from);
            prov.forget(each.from.str());
        }
        for(moved_value &each : moved)
        {
            building.set(key_path::parse(each.to).value(), std::move(each.held));
            prov.record(each.to, std::move(each.recorded));
        }
    }

private:
    const std::set<std::string>                                             &m_collections;
    std::map<std::string, std::map<std::uint64_t, std::size_t>, std::less<>> m_ordinals;

    void assign(const provenance &prov)
    {
        m_ordinals.clear();
        for(const auto &[path, _] : prov.all())
            for(const slot &each : slots_of(path))
                m_ordinals[path.substr(0, each.open)].try_emplace(ordinal_in(path, each), 0);
        for(auto &[_, ordinals] : m_ordinals)
            for(std::size_t next = 0; auto &[ordinal, target] : ordinals)
                target = next++;
    }

    static std::uint64_t ordinal_in(std::string_view path, const slot &at)
    {
        return key_path::ordinal_in_domain(path.substr(at.open + 1, at.close - at.open - 1)).value_or(0);
    }

    std::vector<slot> slots_of(std::string_view path) const
    {
        std::vector<slot> slots;
        std::string       declared;
        for(std::size_t at = 0; at < path.size();)
        {
            const std::size_t      end     = std::min(path.find(key_path::separator, at), path.size());
            const std::string_view segment = path.substr(at, end - at);
            const std::string_view base    = key_path::base_name(segment);
            declared                       = extended_path(declared, base);
            if(base.size() < segment.size() && m_collections.contains(declared))
                slots.push_back({at + base.size(), end - 1});
            at = end + 1;
        }
        return slots;
    }

    std::string renumbered(const std::string &path) const
    {
        std::string target;
        std::size_t copied = 0;
        for(const slot &each : slots_of(path))
        {
            const std::size_t assigned = m_ordinals.find(std::string_view(path).substr(0, each.open))->second.at(ordinal_in(path, each));
            target.append(path, copied, each.open + 1 - copied).append(std::to_string(assigned));
            copied = each.close;
        }
        return target.append(path, copied);
    }
};

}

#endif
