#ifndef HPP_GUARD_NUCLEUS_COMPLETION_ADDRESSED_PATHS_H
#define HPP_GUARD_NUCLEUS_COMPLETION_ADDRESSED_PATHS_H

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/detail/flag_anchor.h"

#include "nucleus/query/schema_query_context.h"

#include "nucleus/schema/schema_registry.h"

#include "nucleus/keyspace/key_path.h"

#include "nucleus/utility/escaped_text.h"

#include <string>
#include <vector>
#include <optional>
#include <iterator>
#include <algorithm>

namespace nucleus::detail {

// Without owners, which no rule on anchors asks for.
inline schema_query_context query_context_of(const schema_registry &schema)
{
    return schema_query_context{schema.elements(), {}, schema.projection(), schema.identity_groups()};
}

// An ordinal that selects no instance is refused rather than read canonically into a surface the argv source cannot address.
inline expected<void, error> check_anchor(const schema_registry &schema, const key_path &anchor)
{
    const std::optional<std::string> element = misplaced_ordinal(query_context_of(schema), anchor);
    if(!element)
        return {};
    return unexpected(error{errc::malformed_source,
                            nucleus::format("completion anchor '{}' carries an ordinal on '{}', which is neither a "
                                            "repeated container nor the one with the primary key",
                                            escaped_text(anchor.str()), escaped_text(*element))});
}

// The declared paths that a flag beneath the anchor can address: those strictly below it.
inline std::vector<key_path> addressed_paths(const schema_registry &schema, const key_path &anchor)
{
    std::vector<key_path> addressed;
    if(leaves_ordinal_out(query_context_of(schema), anchor))
        return addressed;
    const key_path canonical = canonical_anchor(anchor);
    std::ranges::copy_if(schema.surface(), std::back_inserter(addressed), [&canonical](const key_path &path)
                         { return path.starts_with(canonical) && path.size() > canonical.size(); });
    return addressed;
}

}

#endif
