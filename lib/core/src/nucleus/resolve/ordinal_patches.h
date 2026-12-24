#ifndef HPP_GUARD_NUCLEUS_RESOLVE_ORDINAL_PATCHES_H
#define HPP_GUARD_NUCLEUS_RESOLVE_ORDINAL_PATCHES_H

#include "nucleus/resolve/shared_slots.h"
#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/written_ordinals.h"
#include "nucleus/resolve/replacement_index.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"

#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>
#include <algorithm>
#include <functional>

namespace nucleus {

// An argv write whose path spelled `ordinal` as a plain segment. `container` holds the instance and `path` has every ordinal in
// brackets; `plain` tells which of its segments were spelled plainly.
struct ordinal_patch
{
    std::uint64_t            ordinal;
    std::string              container;
    key_path                 path;
    value                    val;
    origin                   prov;
    std::vector<std::size_t> plain;

    std::string instance() const { return container + "[" + std::to_string(ordinal) + "]"; }
};

using patch_references = std::vector<std::reference_wrapper<const ordinal_patch>>;

// Applies the overrides to what a load composed, before its ordinals close up. The index of the replacements holds the ordinals that
// the layers wrote.
class ordinal_patches
{
    struct placed_patch
    {
        std::reference_wrapper<const ordinal_patch> patch;
        std::vector<key_path>                       targets;
        // An override that a replacement supersedes is dropped without a verdict on its ordinal, since the slot may be gone with the instance.
        bool        settled;
        std::size_t counted;
    };

public:
    ordinal_patches(patch_references parked, keyspace &building, provenance &prov, const replacement_index &replaced, const key_path &keyed,
                    const std::set<std::string> &closing)
            : m_building(building)
            , m_provenance(prov)
            , m_replaced(replaced)
            , m_parked(std::move(parked))
            , m_ordinals(prov, closing)
            , m_shared(keyed, prov)
    {
    }

    // One that is refused keeps no other from applying, so that a preview, which drops the refusal, sees the rest.
    expected<void, resolve_fold_error> apply()
    {
        std::optional<error> refused;
        for(const placed_patch &each : placed())
        {
            for(const key_path &target : each.targets)
                write(each.patch, target);
            if(!refused && !each.settled)
                refused = out_of_range(each.patch, each.counted);
        }
        if(refused)
            return unexpected(std::move(refused).value());
        return {};
    }

private:
    keyspace                &m_building;
    provenance              &m_provenance;
    const replacement_index &m_replaced;
    patch_references         m_parked;
    written_ordinals         m_ordinals;
    shared_slots             m_shared;

    static error out_of_range(const ordinal_patch &patch, std::size_t existing)
    {
        return error{errc::schema_violation, nucleus::format("argv ordinal {} for '{}' is out of range: {} instance(s) exist; out of range", patch.ordinal, patch.container, existing)};
    }

    // An instance's own value wins over what it shares within a layer.
    std::size_t precedence(const ordinal_patch &patch) const { return 2 * patch.prov.rank + (m_shared.shares(patch.container) ? 0 : 1); }

    // An override may add an instance behind its last plain ordinal, and one whose last plain ordinal is deeper counts it, whatever
    // their order. So the targets of all are settled from the outside in, before any is written.
    std::vector<placed_patch> placed()
    {
        for(const ordinal_patch &patch : m_parked)
            if(m_shared.shares(patch.container))
                m_shared.watch(patch.container);
        m_shared.read(m_provenance, m_replaced);
        std::vector<placed_patch> all;
        for(const ordinal_patch &patch : m_parked)
            all.push_back({patch, {}, false, 0});
        std::ranges::stable_sort(all, {}, [this](const placed_patch &each)
                                 { return precedence(each.patch); });
        std::vector<std::reference_wrapper<placed_patch>> outer_first(all.begin(), all.end());
        std::ranges::stable_sort(outer_first, {}, [](const placed_patch &each)
                                 { return each.patch.get().plain.back(); });
        for(placed_patch &each : outer_first)
            if(m_shared.shares(each.patch.get().container))
                place_shared(each);
            else
                place(each, each.patch.get().path);
        return all;
    }

    void place_shared(placed_patch &each)
    {
        const ordinal_patch &patch = each.patch;
        for(const key_path &path : m_shared.reached(patch.container, patch.ordinal, patch.path))
            place(each, path);
        each.counted = m_shared.counted(patch.container);
        each.settled = each.settled || m_shared.replaced(patch.path.str(), 2 * patch.prov.rank + 1);
    }

    void place(placed_patch &each, const key_path &path)
    {
        const ordinal_patch &patch  = each.patch;
        const written_target found  = m_ordinals.locate(path, patch.plain);
        const bool           admits = m_replaced.admits(found.path, precedence(patch));
        each.settled                = each.settled || found.exists || !admits;
        each.counted                = found.counted;
        if(!found.exists || !admits)
            return;
        each.targets.push_back(key_path::parse(found.path).value());
        m_ordinals.add(each.targets.back(), patch.plain.back());
        m_shared.note(found.path);
    }

    // A flag may name an inner instance or the element of a list by a bracket, which adds it.
    void write(const ordinal_patch &patch, const key_path &target)
    {
        const std::string path  = target.str();
        const origin     *prior = m_provenance.of(path);
        if(prior != nullptr && prior->rank > patch.prov.rank)
            return;
        m_building.set(target, patch.val);
        m_provenance.record(path, patch.prov);
    }
};

}

#endif
