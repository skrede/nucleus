#ifndef HPP_GUARD_NUCLEUS_SCHEMA_VIOLATION_REPORT_H
#define HPP_GUARD_NUCLEUS_SCHEMA_VIOLATION_REPORT_H

#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/schema_validation.h"

#include "nucleus/format.h"

#include "nucleus/keyspace/key_path.h"

#include "nucleus/diagnostics/key_suggester.h"

#include <span>
#include <string>
#include <vector>

namespace nucleus {

inline std::vector<std::string> declared_paths(const schema_registry &schema)
{
    const std::vector<key_path> surface = schema.surface();
    std::vector<std::string>    known;
    known.reserve(surface.size());
    for(const key_path &path : surface)
        known.push_back(path.str());
    return known;
}

// A path that names a declared element, a concrete instance path included, draws no suggestion.
inline std::string suggestion(const schema_registry &schema, const std::string &path, const std::vector<std::string> &known)
{
    if(schema.recognizes_text(schema.canonical(path).declared))
        return {};
    const std::vector<std::string> near = suggest_keys(path, known, 1);
    if(near.empty())
        return {};
    return nucleus::format(" (did you mean '{}'?)", near.front());
}

// A group violation names its parties precisely, so it draws no suggestion.
inline std::string violation_report(const schema_registry &schema, std::span<const schema_violation> content, std::span<const schema_violation> grouped)
{
    const std::vector<std::string> known = declared_paths(schema);
    std::string                    text  = "schema validation failed:";
    for(const schema_violation &v : content)
        text += nucleus::format("\n  - {}{}", v.reason, suggestion(schema, v.path, known));
    for(const schema_violation &v : grouped)
        text += nucleus::format("\n  - {}", v.reason);
    return text;
}

}

#endif
