#ifndef HPP_GUARD_NUCLEUS_XML_DOCUMENT_LEAVES_H
#define HPP_GUARD_NUCLEUS_XML_DOCUMENT_LEAVES_H

#include "nucleus/xml/xml_rendering.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"

#include "nucleus/detail/emission_record.h"

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/ordinal_sort_key.h"

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <algorithm>

namespace nucleus::xml {

// An empty container element has no value, not even an empty one.
struct document_leaf
{
    std::string              key;
    std::vector<std::string> values;
};

// In the order of the document everything beneath an element follows it directly, so the next leaf alone tells whether it has content.
inline std::vector<document_leaf> without_filled_elements(std::vector<document_leaf> leaves)
{
    std::vector<document_leaf> kept;
    for(std::size_t i = 0; i != leaves.size(); ++i)
    {
        const bool filled = leaves[i].values.empty() && i + 1 != leaves.size() && leaves[i + 1].key.starts_with(leaves[i].key + key_path::separator);
        if(!filled)
            kept.push_back(std::move(leaves[i]));
    }
    return kept;
}

// What the configuration holds, the key that no layer wrote and the empty container elements, in the order of the document.
inline expected<std::vector<document_leaf>, error> document_leaves(const config &config)
{
    const detail::emission_record &record = detail::emission_record_of(config);
    std::vector<document_leaf>     leaves;
    for(const std::string &key : config.keys())
        leaves.push_back({key, config.get_all(key)});
    if(const auto &unwritten = record.unwritten)
    {
        if(unwritten->refusal)
            return unexpected(xml_incompatible(unwritten->path, *unwritten->refusal));
        leaves.push_back({unwritten->path, {unwritten->name}});
    }
    for(const std::string &mark : record.marks)
        leaves.push_back({mark, {}});
    std::stable_sort(leaves.begin(), leaves.end(), [](const document_leaf &left, const document_leaf &right)
                     { return ordinal_sort_key(left.key) < ordinal_sort_key(right.key); });
    return without_filled_elements(std::move(leaves));
}

}

#endif
