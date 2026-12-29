#ifndef HPP_GUARD_NUCLEUS_RESOLVE_GIVEN_LISTS_H
#define HPP_GUARD_NUCLEUS_RESOLVE_GIVEN_LISTS_H

#include "nucleus/resolve/leaf_list_forms.h"
#include "nucleus/resolve/composed_content.h"
#include "nucleus/resolve/replacement_index.h"

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"

#include <map>
#include <set>
#include <ranges>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <string_view>

namespace nucleus {

// What a layer stored of a list that one of its overrides may address too. Only both together tell whether the layer gives it whole.
struct stored_elements
{
    std::string             list;
    std::set<std::uint64_t> ordinals;
    std::size_t             rank;
    bool                    chain;
    // Whether the instance that the load composes only inherits them.
    bool inherited;
    bool indexed;
};

// What the overrides change, before its ordinals close up. `closing` names the declared collections that will. `inherited` holds the
// paths that rank below what an instance gives itself in the same layer. `twice` keeps the lists that are still given in both forms.
// `named` tells whether the instance has a key, so that what a document gives without it is inherited.
struct overridden_content
{
    keyspace                        &building;
    provenance                      &origins;
    const replacement_index         &replaced;
    const std::set<std::string>     &closing;
    std::set<std::string>           &inherited;
    std::vector<list_in_both_forms> &twice;
    bool                             named;

    std::size_t precedence_at(const std::string &path, const origin &held) const { return 2 * held.rank + (inherited.contains(path) ? 0 : 1); }
};

// The ordinals that each layer gives each leaf list of one instance, by precedence. The highest layer that gives a list whole replaces
// what the lower ones gave of it, stored or not.
class given_lists
{
public:
    given_lists()
            : m_given()
            , m_replaced()
    {
    }

    void give(const std::string &list, std::size_t precedence, const std::set<std::uint64_t> &ordinals) { m_given[list][precedence].insert(ordinals.begin(), ordinals.end()); }

    const std::set<std::uint64_t> &given(const std::string &list, std::size_t precedence) { return m_given[list][precedence]; }

    void replace_whole(overridden_content &content)
    {
        for(const auto &[list, layers] : m_given)
        {
            const auto highest_first = std::views::reverse(layers);
            const auto whole         = std::ranges::find_if(highest_first, [](const auto &layer)
                                                            { return gives_whole_list(layer.second); });
            if(whole == highest_first.end())
                continue;
            m_replaced.replace(list, whole->first);
            remove_lower(content, list + "[", whole->first);
        }
        std::erase_if(content.twice, [this](const list_in_both_forms &each)
                      { return !m_replaced.admits(each.list, each.precedence); });
    }

    bool admits(std::string_view element, std::size_t precedence) const { return m_replaced.admits(element, precedence); }

private:
    std::map<std::string, std::map<std::size_t, std::set<std::uint64_t>>> m_given;
    replacement_index                                                     m_replaced;

    static void remove_lower(overridden_content &content, const std::string &elements, std::size_t precedence)
    {
        std::vector<std::string> lower;
        for(auto at = content.origins.all().lower_bound(elements); at != content.origins.all().end() && at->first.starts_with(elements); ++at)
            if(content.precedence_at(at->first, at->second) < precedence)
                lower.push_back(at->first);
        for(const std::string &path : lower)
        {
            content.building.remove(key_path::parse(path).value());
            content.origins.forget(path);
        }
    }
};

}

#endif
