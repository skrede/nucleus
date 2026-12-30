#ifndef HPP_GUARD_NUCLEUS_DETAIL_FLAG_ANCHOR_H
#define HPP_GUARD_NUCLEUS_DETAIL_FLAG_ANCHOR_H

#include "nucleus/query/schema_query_context.h"

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/canonical_path.h"

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>

namespace nucleus::detail {

// Each segment by its base name: the declared paths beneath an anchor have no ordinals.
inline key_path canonical_anchor(const key_path &anchor)
{
    std::vector<std::string> segments;
    for(const std::string &segment : anchor.segments())
        segments.emplace_back(key_path::base_name(segment));
    return key_path(std::move(segments));
}

// The first element whose ordinal selects no instance, since it is neither a repeated container nor the one with the primary key.
inline std::optional<std::string> misplaced_ordinal(const schema_query_context &schema, const key_path &anchor)
{
    std::string element;
    for(const std::string &segment : anchor.segments())
    {
        element = extended_path(element, key_path::base_name(segment));
        if(key_path::is_indexed_segment(segment) && !schema.is_repeated_container(element) && element != schema.primary_key_container())
            return element;
    }
    return std::nullopt;
}

// Whether flags beneath the anchor can state the identifier of a merged collection, which names the entry in place of an ordinal.
// They cannot inside another repeated container: an ordinal of that one in the anchor makes each flag an override, which has to name the entry.
inline bool states_identifier(const schema_query_context &schema, const std::string &collection, const key_path &canonical)
{
    const auto identifier = key_path::parse(schema.merge_identifier_of(collection).value_or(std::string{}));
    if(!identifier || !identifier->starts_with(canonical) || identifier->size() == canonical.size())
        return false;
    for(key_path around = identifier->parent(); !around.empty(); around = around.parent())
        if(const std::string container = around.str(); container != collection && schema.is_repeated_container(container))
            return false;
    return true;
}

// A flag begins behind the anchor, so it can hold the ordinal of the last segment and none before that. The instance of the
// container with the primary key is selected rather than named, so that one may go without.
inline bool leaves_ordinal_out(const schema_query_context &schema, const key_path &anchor)
{
    const key_path canonical = canonical_anchor(anchor);
    std::string    container;
    for(std::size_t depth = 1; depth < anchor.size(); ++depth)
    {
        container = extended_path(container, canonical.segments()[depth - 1]);
        if(!key_path::is_indexed_segment(anchor.segments()[depth - 1]) && schema.is_repeated_container(container) && !states_identifier(schema, container, canonical))
            return true;
    }
    return false;
}

}

#endif
