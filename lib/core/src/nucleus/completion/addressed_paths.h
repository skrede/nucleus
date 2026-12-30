#ifndef HPP_GUARD_NUCLEUS_COMPLETION_ADDRESSED_PATHS_H
#define HPP_GUARD_NUCLEUS_COMPLETION_ADDRESSED_PATHS_H

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/schema_containers.h"

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/canonical_path.h"

#include "nucleus/utility/escaped_text.h"

#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <iterator>
#include <algorithm>

namespace nucleus::detail {

// Read as the flat argv renderer reads an anchor: each segment by its base name, so a
// concrete anchor selects the same canonical subtree its canonical form does.
inline key_path canonical_anchor(const key_path &anchor)
{
    std::vector<std::string> segments;
    for(const std::string &segment : anchor.segments())
        segments.emplace_back(key_path::base_name(segment));
    return key_path(std::move(segments));
}

// An ordinal on any other segment than a repeated container or the one with the primary key selects no instance, so it is
// refused rather than read canonically into a surface the argv source cannot address.
inline expected<void, error> check_anchor(const schema_registry &schema, const key_path &anchor)
{
    std::set<std::string> containers = schema.repeated_container_paths();
    containers.insert(primary_keyed_container(schema.elements()).str());
    std::string container;
    for(const std::string &segment : anchor.segments())
    {
        container = extended_path(container, key_path::base_name(segment));
        if(key_path::is_indexed_segment(segment) && !containers.contains(container))
            return unexpected(error{errc::malformed_source,
                                    nucleus::format("completion anchor '{}' carries an ordinal on '{}', which is neither a "
                                                    "repeated container nor the one with the primary key",
                                                    escaped_text(anchor.str()), escaped_text(container))});
    }
    return {};
}

// A flag begins behind the anchor, so it can hold the ordinal of the last segment and none before that. The instance of the
// container with the primary key is selected rather than named, so that one may go without.
inline bool leaves_ordinal_out(const schema_registry &schema, const key_path &anchor)
{
    const std::set<std::string> containers = schema.repeated_container_paths();
    std::string                 container;
    for(std::size_t depth = 1; depth < anchor.size(); ++depth)
    {
        const std::string &segment = anchor.segments()[depth - 1];
        container                  = extended_path(container, key_path::base_name(segment));
        if(!key_path::is_indexed_segment(segment) && containers.contains(container))
            return true;
    }
    return false;
}

// The declared paths that a flag beneath the anchor can address: those strictly below it.
inline std::vector<key_path> addressed_paths(const schema_registry &schema, const key_path &anchor)
{
    std::vector<key_path> addressed;
    if(leaves_ordinal_out(schema, anchor))
        return addressed;
    const key_path canonical = canonical_anchor(anchor);
    std::ranges::copy_if(schema.surface(), std::back_inserter(addressed), [&canonical](const key_path &path)
                         { return path.starts_with(canonical) && path.size() > canonical.size(); });
    return addressed;
}

}

#endif
