#ifndef HPP_GUARD_NUCLEUS_KEYSPACE_KEY_VALUE_RULE_H
#define HPP_GUARD_NUCLEUS_KEYSPACE_KEY_VALUE_RULE_H

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/canonical_path.h"

#include "nucleus/format.h"

#include "nucleus/utility/display_controls.h"

#include <string>
#include <optional>
#include <string_view>

namespace nucleus {

inline std::optional<std::string> empty_value_fault(const std::string &shown, std::string_view value)
{
    if(!value.empty())
        return std::nullopt;
    return shown + " is empty: an empty value names no instance; give it a value or leave the entry out";
}

// Why `key` cannot name an instance of `container`; nullopt when it can.
template<typename IsDeclared>
std::optional<std::string> key_value_fault(std::string_view container, std::string_view key, IsDeclared is_declared)
{
    const std::string shown = nucleus::format("primary-key value '{}' in container '{}'", detail::displayed_text(key), detail::displayed_text(container));
    if(auto empty = empty_value_fault(shown, key))
        return empty;
    if(key.find(key_path::separator) != std::string_view::npos)
        return nucleus::format("{} holds the path separator '{}'", shown, key_path::separator);
    const bool        indexed = key_path::is_indexed_segment(key);
    const std::string sibling = extended_path(container, indexed ? key_path::base_name(key) : key);
    if(is_declared(sibling))
        return shown + " collides with a declared element of the same name: a strain cannot be keyed by a sibling element's name";
    if(indexed)
        return shown + " is shaped like a repeated-instance ordinal ('[n]'), which this container does not declare a repeated child at; rename the key value";
    return std::nullopt;
}

}

#endif
