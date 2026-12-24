#ifndef HPP_GUARD_NUCLEUS_RESOLVE_COMPOSED_CONTENT_H
#define HPP_GUARD_NUCLEUS_RESOLVE_COMPOSED_CONTENT_H

#include "nucleus/resolve/replacement_index.h"

#include "nucleus/error.h"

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

namespace nucleus {

struct held_value
{
    value       val;
    origin      prov;
    std::size_t precedence;
    bool        own;
};

// A leaf list that one flat layer gives through the instance and without naming it. The load is refused unless something of a higher
// precedence gives the list whole, which is known only once the overrides are placed.
struct list_in_both_forms
{
    std::string list;
    std::size_t precedence;
    error       refusal;
};

// What one instance loads, by the path without the key segment. `collections` names the declared collections whose ordinals must
// close up: those that hold content of the instance's own, and the leaf lists written with ordinals. `list_forms` tells for each
// leaf list and precedence whether the elements are the instance's own, and nothing once it is among `twice`.
struct composed_content
{
    std::map<std::string, held_value>                                  values;
    replacement_index                                                  replaced;
    std::set<std::string>                                              collections;
    std::vector<list_in_both_forms>                                    twice;
    std::map<std::pair<std::string, std::size_t>, std::optional<bool>> list_forms;
};

// The declared containers that repeat, which of the collections merged by key that name no instance are composed, and the declared
// leaf lists that close up.
struct content_reach
{
    const std::set<std::string> &repeated;
    const std::set<std::string> &unnamed;
    const std::set<std::string> &lists;
};

inline void note_collections(composed_content &content, const std::set<std::string> &repeated, const std::string &declared)
{
    for(const std::string &collection : repeated)
        if(declared == collection || (declared.starts_with(collection) && declared[collection.size()] == key_path::separator))
            content.collections.insert(collection);
}

// The paths whose value the instance only inherits from one of these layers.
inline std::set<std::string> inherited_from(const composed_content &content, const std::set<std::size_t> &ranks)
{
    std::set<std::string> inherited;
    if(!ranks.empty())
        for(const auto &[path, held] : content.values)
            if(held.precedence == 2 * held.prov.rank && ranks.contains(held.prov.rank))
                inherited.insert(path);
    return inherited;
}

inline void lay_content(composed_content &&content, keyspace &building, provenance &prov)
{
    for(auto &[path, held] : content.values)
    {
        building.set(key_path::parse(path).value(), std::move(held.val));
        prov.record(path, std::move(held.prov));
    }
}

}

#endif
