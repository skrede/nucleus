#ifndef HPP_GUARD_NUCLEUS_RESOLVE_ORDINAL_PATCHES_H
#define HPP_GUARD_NUCLEUS_RESOLVE_ORDINAL_PATCHES_H

#include "nucleus/resolve/given_lists.h"
#include "nucleus/resolve/shared_slots.h"
#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/written_ordinals.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/provenance.h"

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
// the layers wrote. `stored` holds what the layers of the overrides stored of the lists that these may address.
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
    ordinal_patches(patch_references parked, const std::vector<stored_elements> &stored, const overridden_content &content, const key_path &keyed)
            : m_content(content)
            , m_stored(stored)
            , m_parked(std::move(parked))
            , m_ordinals(content.origins, content.closing)
            , m_shared(keyed, content.origins)
    {
    }

    // One that is refused keeps no other from applying, so that a preview, which drops the refusal, sees the rest.
    expected<void, resolve_fold_error> apply()
    {
        const std::vector<placed_patch> all   = placed();
        given_lists                     lists = given(all);
        lists.replace_whole(m_content);
        std::optional<error> refused;
        for(const placed_patch &each : all)
        {
            for(const key_path &target : each.targets)
                if(lists.admits(target.str(), precedence(each.patch)))
                    write(each.patch, target);
            if(!refused && !each.settled)
                refused = out_of_range(each.patch, each.counted);
        }
        if(refused)
            return unexpected(std::move(refused).value());
        return {};
    }

private:
    overridden_content                  m_content;
    const std::vector<stored_elements> &m_stored;
    patch_references                    m_parked;
    written_ordinals                    m_ordinals;
    shared_slots                        m_shared;

    static error out_of_range(const ordinal_patch &patch, std::size_t existing)
    {
        return error{errc::schema_violation, nucleus::format("argv ordinal {} for '{}' is out of range: {} instance(s) exist; out of range", patch.ordinal, patch.container, existing)};
    }

    // An instance's own value wins over what it shares within a layer.
    std::size_t precedence(const ordinal_patch &patch) const { return 2 * patch.prov.rank + (m_shared.shares(patch.container) ? 0 : 1); }

    // An override names no instance, so the list that it counts for in a document is the inherited one.
    std::size_t counted_at(const ordinal_patch &patch) const { return precedence(patch) - (m_content.named && patch.prov.inheritance_layer.has_value() ? 1 : 0); }

    // An override may add an instance behind its last plain ordinal, and one whose last plain ordinal is deeper counts it, whatever
    // their order. So the targets of all are settled from the outside in, before any is written.
    std::vector<placed_patch> placed()
    {
        for(const ordinal_patch &patch : m_parked)
            if(m_shared.shares(patch.container))
                m_shared.watch(patch.container);
        m_shared.read(m_content.origins, m_content.replaced);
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
        const bool           admits = m_content.replaced.admits(found.path, precedence(patch));
        each.settled                = each.settled || found.exists || !admits;
        each.counted                = found.counted;
        if(!found.exists || !admits)
            return;
        each.targets.push_back(key_path::parse(found.path).value());
        m_ordinals.add(each.targets.back(), patch.plain.back());
        m_shared.note(found.path);
    }

    // No override gives a container a value, so a target that ends in an ordinal is the element of a list.
    given_lists given(const std::vector<placed_patch> &all) const
    {
        given_lists lists;
        for(const placed_patch &each : all)
            for(const key_path &target : each.targets)
                if(const std::string path = target.str(); path.ends_with(']'))
                    lists.give(path.substr(0, path.rfind('[')), counted_at(each.patch), {key_path::ordinal_of(target.leaf())});
        for(const stored_elements &each : m_stored)
            if(!m_shared.shares(each.list))
                lists.give(each.list, 2 * each.rank + (each.inherited ? 0 : 1), each.ordinals);
            else
                for(const std::string &list : m_shared.in_every_instance(each.list))
                    lists.give(list, 2 * each.rank, each.ordinals);
        return lists;
    }

    // A flag may name an inner instance or the element of a list by a bracket, which adds it.
    void write(const ordinal_patch &patch, const key_path &target)
    {
        const std::string path  = target.str();
        const origin     *prior = m_content.origins.of(path);
        if(prior != nullptr && m_content.precedence_at(path, *prior) > precedence(patch))
            return;
        if(m_shared.shares(patch.container))
            m_content.inherited.insert(path);
        m_content.building.set(target, patch.val);
        m_content.origins.record(path, patch.prov);
    }
};

}

#endif
