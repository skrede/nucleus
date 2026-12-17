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

struct misspelling
{
    std::string path;
    bool        beneath_the_key;
};

// Directly beneath the strain's container any segment is a legitimate key, so that position is left out.
inline std::vector<misspelling> misspellings_of(const cell &at, const std::string &path)
{
    const std::vector<std::string> steps     = steps_of(path);
    const bool                     has_a_key = strained(at) && path.starts_with(enclosing_path(at) + "/");
    const std::size_t              key_depth = steps_of(enclosing_path(at)).size();
    std::vector<misspelling>       misspelled;
    for(std::size_t depth = 0; depth <= steps.size(); ++depth)
    {
        if(has_a_key && depth == key_depth)
            continue;
        std::string text;
        for(std::size_t step = 0; step < steps.size(); ++step)
            text = joined(step == depth ? joined(text, "undeclared") : text, steps[step]);
        misspelled.push_back({depth == steps.size() ? joined(text, "undeclared") : text, has_a_key && depth == key_depth + 1});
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

// All that the instance holds moves together, because a route that loses only one leaf is refused for a missing
// identifier instead. The name stays, because its own misspelling would be reason enough to refuse the load.
inline entries content_beneath_an_undeclared_segment(const cell &at, entries values)
{
    const std::string instance = enclosing_path(at) + "/primary/";
    for(auto &[path, value] : values)
        if(path.starts_with(instance) && path != instance + "name")
            path.insert(instance.size(), "undeclared/");
    return values;
}

// An undeclared segment accepted anywhere but beneath the key is reported alone, so the known position cannot cover it.
inline verdict judge_misspellings(const cell &at, const config_space &space, const entries &supplied)
{
    std::string beneath_the_key;
    std::string elsewhere;
    if(const entries moved = content_beneath_an_undeclared_segment(at, supplied); moved != supplied)
    {
        const load_result loaded = load_flat(space, moved);
        (loaded ? beneath_the_key : elsewhere) += fault_of(enclosing_path(at) + "/primary/undeclared/*", loaded);
    }
    for(std::size_t index = 0; index < supplied.size(); ++index)
        for(const misspelling &each : misspellings_of(at, supplied[index].first))
        {
            entries values                = supplied;
            values[index].first           = each.path;
            const load_result loaded      = load_flat(space, std::move(values));
            const bool        known_place = loaded && each.beneath_the_key;
            (known_place ? beneath_the_key : elsewhere) += fault_of(each.path, loaded);
        }
    if(!elsewhere.empty())
        return violated(elsewhere);
    return beneath_the_key.empty() ? holds() : violated("only directly beneath the strain key: " + beneath_the_key);
}

inline verdict refuses_undeclared_segments(const cell &at)
{
    const expected<config_space, error> space = space_of(at);
    if(!space)
        return refused(outcome::refused_schema, space.error());
    const entries supplied = with_strain(at, flat_entries(at));
    if(const load_result unchanged = load_flat(*space, supplied); !unchanged)
        return refused(outcome::refused_load, unchanged.error());
    return judge_misspellings(at, *space, supplied);
}

}

#endif
