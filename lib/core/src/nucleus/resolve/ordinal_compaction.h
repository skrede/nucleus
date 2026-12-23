#ifndef HPP_GUARD_NUCLEUS_RESOLVE_ORDINAL_COMPACTION_H
#define HPP_GUARD_NUCLEUS_RESOLVE_ORDINAL_COMPACTION_H

#include "nucleus/resolve/composed_content.h"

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
#include <optional>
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

public:
    explicit ordinal_compaction(const std::set<std::string> &collections)
            : m_collections(collections)
    {
    }

    void compact(composed_content &content)
    {
        if(m_collections.empty())
            return;
        assign(content);
        std::map<std::string, held_value> values;
        for(auto &[path, held] : content.values)
            if(auto target = renumbered(path))
                values.emplace_hint(values.end(), std::move(target).value(), std::move(held));
        replacement_index replaced;
        for(const auto &[unit, precedence] : content.replaced.all())
            if(const auto target = renumbered(unit))
                replaced.replace(target.value(), precedence);
        content.values   = std::move(values);
        content.replaced = std::move(replaced);
    }

private:
    const std::set<std::string>                                             &m_collections;
    std::map<std::string, std::map<std::uint64_t, std::size_t>, std::less<>> m_ordinals;

    void assign(const composed_content &content)
    {
        m_ordinals.clear();
        for(const auto &[path, _] : content.values)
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

    // Nothing for a unit whose instance holds no value any more.
    std::optional<std::string> renumbered(const std::string &path) const
    {
        std::string target;
        std::size_t copied = 0;
        for(const slot &each : slots_of(path))
        {
            const auto collection = m_ordinals.find(std::string_view(path).substr(0, each.open));
            if(collection == m_ordinals.end())
                return std::nullopt;
            const auto assigned = collection->second.find(ordinal_in(path, each));
            if(assigned == collection->second.end())
                return std::nullopt;
            target.append(path, copied, each.open + 1 - copied).append(std::to_string(assigned->second));
            copied = each.close;
        }
        return target.append(path, copied);
    }
};

// Renumbers the elements of one stored leaf list. No element moves up, so in ascending order the target is always free.
inline void close_leaf_list(keyspace &building, provenance &prov, const std::string &list)
{
    const std::string               prefix = list + "[";
    std::map<std::uint64_t, origin> elements;
    for(auto at = prov.all().lower_bound(prefix); at != prov.all().end() && at->first.starts_with(prefix); ++at)
        elements.emplace(key_path::ordinal_in_domain(std::string_view(at->first).substr(prefix.size(), at->first.size() - prefix.size() - 1)).value_or(0), at->second);
    for(std::uint64_t next = 0; const auto &[ordinal, recorded] : elements)
    {
        const std::uint64_t target = next++;
        if(target == ordinal)
            continue;
        const key_path from = key_path::parse(prefix + std::to_string(ordinal) + "]").value();
        const key_path to   = key_path::parse(prefix + std::to_string(target) + "]").value();
        building.set(to, *building.find(from));
        building.remove(from);
        prov.forget(from.str());
        prov.record(to.str(), recorded);
    }
}

}

#endif
