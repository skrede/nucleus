#ifndef HPP_GUARD_NUCLEUS_RESOLVE_ORDINAL_PATCHES_H
#define HPP_GUARD_NUCLEUS_RESOLVE_ORDINAL_PATCHES_H

#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/replacement_index.h"
#include "nucleus/resolve/ordinal_compaction.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"

#include <map>
#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>
#include <algorithm>
#include <functional>
#include <string_view>

namespace nucleus {

// An argv write whose path spelled `ordinal` as a plain segment. `container` holds the instance and `path` has every ordinal in brackets.
struct ordinal_patch
{
    std::size_t ordinal;
    std::string container;
    key_path    path;
    value       val;
    origin      prov;

    std::string instance() const { return container + "[" + std::to_string(ordinal) + "]"; }
};

using patch_references = std::vector<std::reference_wrapper<const ordinal_patch>>;

// Applies the overrides to what a load composed. The ordinals and the index of the replacements are those of the result. Beside
// instances of `keyed` that are named by ordinal, an override that names none is shared: it applies in each that holds the slot.
class ordinal_patches
{
    // The instances named by ordinal that hold a slot, by its container without the ordinal of the instance and its own ordinal.
    using slot_holders = std::map<std::pair<std::string, std::size_t>, std::set<std::string>>;

public:
    ordinal_patches(patch_references parked, const replacement_index &replaced, const key_path &keyed)
            : m_keyed(keyed.str())
            , m_by_ordinal(false)
            , m_replaced(replaced)
            , m_parked(std::move(parked))
    {
    }

    // An override that a replacement supersedes is dropped before its ordinal is judged, since the slot may be gone with the instance.
    // One that is refused keeps no other from applying, so that a preview, which drops the refusal, sees the rest.
    expected<void, resolve_fold_error> apply(keyspace &building, provenance &prov)
    {
        if(m_parked.empty())
            return {};
        collect(building);
        std::optional<error> refused;
        for(const ordinal_patch &patch : by_precedence())
        {
            const std::set<std::size_t> &existing = m_ordinals.find(patch.container)->second;
            if(existing.contains(patch.ordinal))
                write_all(building, prov, patch);
            else if(!refused && (shared(patch) ? m_shared_replaced : m_replaced).admits(patch.path.str(), 2 * patch.prov.rank + 1))
                refused = out_of_range(patch, existing.size());
        }
        for(const std::string &list : m_lists)
            close_leaf_list(building, prov, list);
        if(refused)
            return unexpected(std::move(refused).value());
        return {};
    }

private:
    std::string                                               m_keyed;
    bool                                                      m_by_ordinal;
    slot_holders                                              m_holders;
    const replacement_index                                  &m_replaced;
    replacement_index                                         m_shared_replaced;
    std::set<std::string>                                     m_lists;
    patch_references                                          m_parked;
    std::map<std::string, std::set<std::size_t>, std::less<>> m_ordinals;

    static error out_of_range(const ordinal_patch &patch, std::size_t existing)
    {
        return error{errc::schema_violation, nucleus::format("argv ordinal {} for '{}' is out of range: {} instance(s) exist; out of range", patch.ordinal, patch.container, existing)};
    }

    bool names_ordinal(std::string_view path) const { return !m_keyed.empty() && path.starts_with(m_keyed) && path.substr(m_keyed.size()).starts_with('['); }

    bool shared(const ordinal_patch &patch) const
    {
        return m_by_ordinal && patch.container.starts_with(m_keyed) && patch.container[m_keyed.size()] == key_path::separator;
    }

    // An instance's own value wins over what it shares within a layer.
    std::size_t precedence(const ordinal_patch &patch) const { return 2 * patch.prov.rank + (shared(patch) ? 0 : 1); }

    patch_references by_precedence() const
    {
        patch_references ordered = m_parked;
        std::ranges::stable_sort(ordered, {}, [this](const ordinal_patch &patch)
                                 { return precedence(patch); });
        return ordered;
    }

    // The ordinals in use, for the containers that an override addresses.
    void collect(const keyspace &building)
    {
        for(const ordinal_patch &patch : m_parked)
            m_ordinals.try_emplace(patch.container);
        for(const key_path &path : building.paths())
            note(path.str());
        if(m_by_ordinal)
            for(const auto &[unit, precedence] : m_replaced.all())
                if(names_ordinal(unit))
                    m_shared_replaced.replace(m_keyed + unit.substr(unit.find(']', m_keyed.size()) + 1), precedence);
    }

    void note(const std::string &path)
    {
        note_ordinals(path, {});
        if(!names_ordinal(path))
            return;
        m_by_ordinal          = true;
        const std::size_t end = path.find(']', m_keyed.size()) + 1;
        note_ordinals(m_keyed + path.substr(end), path.substr(0, end));
    }

    void note_ordinals(std::string_view path, const std::string &holder)
    {
        for(std::size_t open = path.find('['); open != std::string_view::npos; open = path.find('[', open + 1))
        {
            const auto held = m_ordinals.find(path.substr(0, open));
            if(held == m_ordinals.end())
                continue;
            const auto ordinal = key_path::ordinal_in_domain(path.substr(open + 1, path.find(']', open) - open - 1));
            if(!ordinal)
                continue;
            held->second.insert(static_cast<std::size_t>(*ordinal));
            if(!holder.empty())
                m_holders[{held->first, static_cast<std::size_t>(*ordinal)}].insert(holder);
        }
    }

    void write_all(keyspace &building, provenance &prov, const ordinal_patch &patch)
    {
        if(!shared(patch))
            return write(building, prov, patch, patch.path);
        const std::string inside = patch.path.str().substr(m_keyed.size());
        for(const std::string &holder : m_holders[{patch.container, patch.ordinal}])
            write(building, prov, patch, key_path::parse(holder + inside).value());
    }

    // A flag may name an inner instance or the element of a list by a bracket, which adds it. No other value stands at an ordinal.
    void write(keyspace &building, provenance &prov, const ordinal_patch &patch, const key_path &target)
    {
        const std::string path  = target.str();
        const origin     *prior = prov.of(path);
        if(!m_replaced.admits(path, precedence(patch)) || (prior != nullptr && prior->rank > patch.prov.rank))
            return;
        building.set(target, patch.val);
        prov.record(path, patch.prov);
        note(path);
        if(path.ends_with(']'))
            m_lists.insert(path.substr(0, path.rfind('[')));
    }
};

}

#endif
