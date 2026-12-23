#ifndef HPP_GUARD_NUCLEUS_RESOLVE_ORDINAL_PATCHES_H
#define HPP_GUARD_NUCLEUS_RESOLVE_ORDINAL_PATCHES_H

#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/replacement_index.h"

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
};

// Applies the overrides to what a load composed. The ordinals and the index of the replacements are those of the result.
class ordinal_patches
{
public:
    ordinal_patches(const std::vector<ordinal_patch> &parked, const replacement_index &replaced)
            : m_replaced(replaced)
            , m_parked(parked)
    {
    }

    // An override that a replacement supersedes is dropped before its ordinal is judged, since the slot may be gone with the instance.
    expected<void, resolve_fold_error> apply(keyspace &building, provenance &prov)
    {
        if(m_parked.empty())
            return {};
        collect(building);
        for(const ordinal_patch &patch : m_parked)
        {
            if(!m_replaced.admits(patch.path.str(), 2 * patch.prov.rank + 1))
                continue;
            const std::set<std::size_t> &existing = m_ordinals.find(patch.container)->second;
            if(!existing.contains(patch.ordinal))
                return unexpected(error{errc::schema_violation, nucleus::format("argv ordinal {} for '{}' is out of range: "
                                                                                "{} instance(s) exist; out of range",
                                                                                patch.ordinal, patch.container, existing.size())});
            write(building, prov, patch);
        }
        return {};
    }

private:
    const replacement_index                                  &m_replaced;
    const std::vector<ordinal_patch>                         &m_parked;
    std::map<std::string, std::set<std::size_t>, std::less<>> m_ordinals;

    // The ordinals in use, for the containers that an override addresses.
    void collect(const keyspace &building)
    {
        m_ordinals.clear();
        for(const ordinal_patch &patch : m_parked)
            m_ordinals.try_emplace(patch.container);
        for(const key_path &path : building.paths())
            note(path.str());
    }

    void note(std::string_view path)
    {
        for(std::size_t open = path.find('['); open != std::string_view::npos; open = path.find('[', open + 1))
        {
            const auto held = m_ordinals.find(path.substr(0, open));
            if(held == m_ordinals.end())
                continue;
            if(const auto ordinal = key_path::ordinal_in_domain(path.substr(open + 1, path.find(']', open) - open - 1)))
                held->second.insert(static_cast<std::size_t>(*ordinal));
        }
    }

    // A flag may name an inner instance by a bracket, which adds that instance.
    void write(keyspace &building, provenance &prov, const ordinal_patch &patch)
    {
        const std::string path  = patch.path.str();
        const origin     *prior = prov.of(path);
        if(prior != nullptr && prior->rank > patch.prov.rank)
            return;
        building.set(patch.path, patch.val);
        prov.record(path, patch.prov);
        note(path);
    }
};

}

#endif
