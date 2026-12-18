#ifndef HPP_GUARD_NUCLEUS_XML_EMPTY_INSTANCE_H
#define HPP_GUARD_NUCLEUS_XML_EMPTY_INSTANCE_H

#include "nucleus/capability.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/value.h"

#include "nucleus/schema/projection.h"

#include <ranges>
#include <string>
#include <vector>
#include <cstddef>
#include <iterator>
#include <algorithm>
#include <string_view>

namespace nucleus {

// An undeclared element that reads as an instance key and holds only empty containers would name an instance of its own. Its
// entries, from `first` on, are replaced by one value at its path for the core to refuse. The entries are looked at first, since
// most elements hold a value and the canonical form of the path costs allocations.
inline void refuse_empty_instance(std::vector<keyspace_entry> &entries, std::size_t first, const std::string &path, const capability_descriptor &caps,
                                  const schema_projection &proj)
{
    if(!std::ranges::all_of(entries | std::views::drop(first), &value::is_empty_element, &keyspace_entry::value) || !proj.canonical(path).ends_in_key)
        return;
    entries.erase(std::next(entries.begin(), static_cast<std::ptrdiff_t>(first)), entries.end());
    entries.push_back(make_entry(path, value::view(std::string_view{}), caps));
}

}

#endif
