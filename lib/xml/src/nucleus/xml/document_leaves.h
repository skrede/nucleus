#ifndef HPP_GUARD_NUCLEUS_XML_DOCUMENT_LEAVES_H
#define HPP_GUARD_NUCLEUS_XML_DOCUMENT_LEAVES_H

#include "nucleus/xml/xml_rendering.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"

#include "nucleus/detail/emission_record.h"

#include "nucleus/keyspace/ordinal_sort_key.h"

#include <string>
#include <vector>
#include <algorithm>

namespace nucleus::xml {

struct document_leaf
{
    std::string              key;
    std::vector<std::string> values;
};

// What the configuration holds and the key that no layer wrote, in the order of the document.
inline expected<std::vector<document_leaf>, error> document_leaves(const config &config)
{
    std::vector<document_leaf> leaves;
    for(const std::string &key : config.keys())
        leaves.push_back({key, config.get_all(key)});
    if(const auto &unwritten = detail::emission_record_of(config).unwritten)
    {
        if(unwritten->refusal)
            return unexpected(xml_incompatible(unwritten->path, *unwritten->refusal));
        leaves.push_back({unwritten->path, {unwritten->name}});
    }
    std::stable_sort(leaves.begin(), leaves.end(), [](const document_leaf &left, const document_leaf &right)
                     { return ordinal_sort_key(left.key) < ordinal_sort_key(right.key); });
    return leaves;
}

}

#endif
