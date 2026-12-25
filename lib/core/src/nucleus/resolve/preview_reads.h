#ifndef HPP_GUARD_NUCLEUS_RESOLVE_PREVIEW_READS_H
#define HPP_GUARD_NUCLEUS_RESOLVE_PREVIEW_READS_H

#include "nucleus/resolve/override_index.h"
#include "nucleus/resolve/leaf_list_forms.h"
#include "nucleus/resolve/preview_content.h"
#include "nucleus/resolve/content_admission.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/preview_composition.h"
#include "nucleus/resolve/strain_scope_bounds.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/provenance.h"

#include <map>
#include <string>
#include <vector>
#include <cassert>
#include <cstddef>
#include <utility>

namespace nucleus {

// What previews read outside the content of their own instance. Such content names no instance, so an instance changes it only by
// the layers that its scope admits there: it is composed once for all instances that admit the same layers.
class preview_reads
{
    struct shared_content
    {
        preview_selection                                chosen;
        preview_part                                     folded;
        std::map<std::size_t, bool>                      chain_layers;
        std::map<std::vector<std::size_t>, preview_part> settled;
    };

public:
    preview_reads(const preview_content &content, const preview_composition &composition, const keyed_merge_state &keyed, const override_index &overrides,
                  const leaf_list_forms &lists)
            : m_content(content)
            , m_composition(composition)
            , m_keyed(keyed)
            , m_overrides(overrides)
            , m_lists(lists)
            , m_shared()
    {
    }

    void clear() { m_shared.clear(); }

    // Lays the value at `target` in the view, as an instance with this scope loads it.
    void read(const strain_scope_bounds &scope, const key_path &target, preview_part &view)
    {
        const std::string       path = target.str();
        const std::string       part = part_around(path);
        const composed_instance none{{}, {}, &scope};
        if(!part.empty() || m_content.displaced(path))
        {
            copy(target, path, settled(shared_at(part, path), none), view);
            return;
        }
        // One version of one value costs less to compose than to keep.
        preview_selection chosen;
        m_content.lay(chosen, path);
        if(const auto alone = m_composition.settled(m_content.laid(chosen), chosen, none))
            copy(target, path, alone.value(), view);
    }

private:
    const preview_content                &m_content;
    const preview_composition            &m_composition;
    const keyed_merge_state              &m_keyed;
    const override_index                 &m_overrides;
    const leaf_list_forms                &m_lists;
    std::map<std::string, shared_content> m_shared;

    // The outermost part around the path that settles only as a whole: a collection merged by key, a list whose ordinals close up, or
    // an instance that an override addresses. Empty where the path stands alone.
    std::string part_around(const std::string &path) const
    {
        for(std::size_t bracket = path.find('['); bracket != std::string::npos; bracket = path.find('[', bracket + 1))
        {
            const std::string collection = path.substr(0, bracket);
            if(m_keyed.unnamed().contains(collection) || m_lists.indexed_lists().contains(collection))
                return collection + "[";
            if(std::string instance = path.substr(0, path.find(']', bracket) + 1); m_overrides.addresses(instance))
                return instance;
        }
        return {};
    }

    static void copy(const key_path &target, const std::string &path, const preview_part &from, preview_part &view)
    {
        const value *held = from.building.find(target);
        if(held == nullptr)
            return;
        const origin *recorded = from.origins.of(path);
        assert(recorded != nullptr && "a stored path without provenance");
        view.building.set(target, *held);
        view.origins.record(path, *recorded);
    }

    shared_content &shared_at(const std::string &part, const std::string &path)
    {
        const auto [at, first] = m_shared.try_emplace(part.empty() ? path : part);
        shared_content &shared = at->second;
        if(!first)
            return shared;
        if(part.empty())
            m_content.lay(shared.chosen, path);
        else
            shared.chosen = m_content.whole(part);
        shared.folded       = m_content.laid(shared.chosen);
        shared.chain_layers = m_composition.chain_layers(shared.folded, shared.chosen);
        return shared;
    }

    // Content that does not compose holds nothing to read.
    const preview_part &settled(shared_content &shared, const composed_instance &none) const
    {
        std::vector<std::size_t> admitted;
        for(const auto &[rank, chain] : shared.chain_layers)
            if(content_admission::admits(none, false, rank, chain))
                admitted.push_back(rank);
        const auto [at, first] = shared.settled.try_emplace(std::move(admitted));
        if(first)
            if(auto composed = m_composition.settled(shared.folded, shared.chosen, none))
                at->second = std::move(composed).value();
        return at->second;
    }
};

}

#endif
