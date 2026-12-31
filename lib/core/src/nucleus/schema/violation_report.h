#ifndef HPP_GUARD_NUCLEUS_SCHEMA_VIOLATION_REPORT_H
#define HPP_GUARD_NUCLEUS_SCHEMA_VIOLATION_REPORT_H

#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/schema_validation.h"

#include "nucleus/format.h"

#include "nucleus/detail/message_format.h"

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/canonical_path.h"

#include "nucleus/diagnostics/key_suggester.h"

#include <span>
#include <string>
#include <vector>
#include <utility>

namespace nucleus {

inline std::vector<std::string> suggestible_paths(const schema_registry &schema)
{
    std::vector<std::string> known;
    for(const key_path &path : schema.surface())
        if(std::string text = path.str(); !schema.is_container(text))
            known.push_back(std::move(text));
    return known;
}

// A path that names a declared element, a concrete instance path included, draws no suggestion.
inline std::string suggestion(const schema_registry &schema, const std::string &path, const std::vector<std::string> &known)
{
    const canonical_path at = schema.canonical(path);
    if(!at.ends_in_key && schema.recognizes_text(at.declared))
        return {};
    const std::vector<std::string> near = suggest_keys(at.ends_in_key ? extended_path(at.declared, at.key) : at.declared, known, 1);
    if(near.empty())
        return {};
    return detail::message(" (did you mean '{}'?)", near.front());
}

// A group violation names its parties precisely, so it draws no suggestion.
inline std::string violation_report(const schema_registry &schema, std::span<const schema_violation> content, std::span<const schema_violation> grouped)
{
    const std::vector<std::string> known = suggestible_paths(schema);
    std::string                    text  = "schema validation failed:";
    for(const schema_violation &v : content)
        text += nucleus::format("\n  - {}{}", v.reason, suggestion(schema, v.path, known));
    for(const schema_violation &v : grouped)
        text += nucleus::format("\n  - {}", v.reason);
    return text;
}

}

#endif
