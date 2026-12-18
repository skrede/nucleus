#ifndef HPP_GUARD_NUCLEUS_XML_EMPTY_INSTANCE_H
#define HPP_GUARD_NUCLEUS_XML_EMPTY_INSTANCE_H

#include "nucleus/capability.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/value.h"

#include <ranges>
#include <string>
#include <vector>
#include <cstddef>
#include <iterator>
#include <algorithm>
#include <string_view>

namespace nucleus {

// An undeclared element that reads as an instance key and holds only empty containers would name an instance of its own. Its
// entries, from `first` on, are replaced by one value at its path for the core to refuse.
inline void refuse_empty_instance(std::vector<keyspace_entry> &entries, std::size_t first, const std::string &path, const capability_descriptor &caps)
{
    if(!std::ranges::all_of(entries | std::views::drop(first), &value::is_empty_element, &keyspace_entry::value))
        return;
    entries.erase(std::next(entries.begin(), static_cast<std::ptrdiff_t>(first)), entries.end());
    entries.push_back(make_entry(path, value::view(std::string_view{}), caps));
}

}

#endif
