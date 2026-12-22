#ifndef HPP_GUARD_NUCLEUS_RESOLVE_COMPOSED_CONTENT_H
#define HPP_GUARD_NUCLEUS_RESOLVE_COMPOSED_CONTENT_H

#include "nucleus/resolve/replacement_index.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"

#include <map>
#include <set>
#include <string>
#include <cstddef>
#include <utility>

namespace nucleus {

struct held_value
{
    value       val;
    origin      prov;
    std::size_t precedence;
    bool        own;
};

// What one instance loads, by the path without the key segment. `collections` names the declared collections whose ordinals must
// close up: those that hold content of the instance's own.
struct composed_content
{
    std::map<std::string, held_value> values;
    replacement_index                 replaced;
    std::set<std::string>             collections;
};

// The declared containers that repeat, and which of the collections merged by key that name no instance are composed.
struct content_reach
{
    const std::set<std::string> &repeated;
    const std::set<std::string> &unnamed;
};

inline void note_collections(composed_content &content, const std::set<std::string> &repeated, const std::string &declared)
{
    for(const std::string &collection : repeated)
        if(declared == collection || (declared.starts_with(collection) && declared[collection.size()] == key_path::separator))
            content.collections.insert(collection);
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
