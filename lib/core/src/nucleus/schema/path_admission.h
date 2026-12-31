#ifndef HPP_GUARD_NUCLEUS_SCHEMA_PATH_ADMISSION_H
#define HPP_GUARD_NUCLEUS_SCHEMA_PATH_ADMISSION_H

#include "nucleus/schema/schema_registry.h"

#include "nucleus/detail/message_format.h"

#include "nucleus/keyspace/canonical_path.h"

#include <string>
#include <optional>
#include <string_view>

namespace nucleus {

inline bool names_container(const schema_registry &schema, const canonical_path &at)
{
    return !at.ends_in_key && schema.is_container(at.declared);
}

// Why the schema admits no value at that path; nullopt when it does. The message quotes `written`, the source's own spelling.
inline std::optional<std::string> path_fault(const schema_registry &schema, const canonical_path &at, std::string_view written)
{
    if(names_container(schema, at))
        return detail::message("path '{}' names a container, which carries no value of its own", written);
    if(at.ends_in_key || !schema.recognizes_text(at.declared))
        return detail::message("path '{}' is not declared by the schema", written);
    return std::nullopt;
}

}

#endif
