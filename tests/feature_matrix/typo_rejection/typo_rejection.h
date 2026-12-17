#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_TYPO_REJECTION_TYPO_REJECTION_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_TYPO_REJECTION_TYPO_REJECTION_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/schema_factory.h"
#include "feature_matrix/overlay_factory.h"
#include "feature_matrix/document_factory.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <string>
#include <vector>
#include <cstddef>
#include <utility>

namespace nucleus::feature_matrix {

// Without a document the flat paths define the strain themselves, so they spell its key.
inline entries with_strain(const cell &at, entries values)
{
    if(!strained(at))
        return values;
    const std::string server = enclosing_path(at) + "/";
    for(auto &[path, value] : values)
        if(path.starts_with(server))
            path.insert(server.size(), "primary/");
    values.emplace_back(server + "primary/name", "primary");
    return values;
}

inline load_result load_flat(const config_space &space, entries values)
{
    return load_config(space, source_stack{runtime_source(std::move(values))});
}

// Directly beneath the strain's container any segment is a legitimate key, so that position is left out.
inline std::vector<std::string> misspellings_of(const cell &at, const std::string &path)
{
    const std::vector<std::string> steps     = steps_of(path);
    const bool                     has_a_key = strained(at) && path.starts_with(enclosing_path(at) + "/");
    const std::size_t              key_depth = steps_of(enclosing_path(at)).size();
    std::vector<std::string>       misspelled;
    for(std::size_t depth = 0; depth <= steps.size(); ++depth)
    {
        if(has_a_key && depth == key_depth)
            continue;
        std::string text;
        for(std::size_t step = 0; step < steps.size(); ++step)
            text = joined(step == depth ? joined(text, "undeclared") : text, steps[step]);
        misspelled.push_back(depth == steps.size() ? joined(text, "undeclared") : text);
    }
    return misspelled;
}

inline std::string fault_of(const std::string &path, const load_result &loaded)
{
    if(loaded)
        return "accepted " + path + "; ";
    if(loaded.error().code == errc::schema_violation)
        return "";
    return path + " gave " + refused(outcome::refused_load, loaded.error()).reason + "; ";
}

inline verdict refuses_undeclared_segments(const cell &at)
{
    const expected<config_space, error> space = space_of(at);
    if(!space)
        return refused(outcome::refused_schema, space.error());
    const entries supplied = with_strain(at, flat_entries(at));
    if(const load_result unchanged = load_flat(*space, supplied); !unchanged)
        return refused(outcome::refused_load, unchanged.error());
    std::string faults;
    for(std::size_t index = 0; index < supplied.size(); ++index)
        for(const std::string &path : misspellings_of(at, supplied[index].first))
        {
            entries values      = supplied;
            values[index].first = path;
            faults += fault_of(path, load_flat(*space, std::move(values)));
        }
    return faults.empty() ? holds() : violated(faults);
}

}

#endif
