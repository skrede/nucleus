#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_CONSERVATION_CONSERVATION_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_CONSERVATION_CONSERVATION_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/cell_load.h"
#include "feature_matrix/schema_factory.h"
#include "feature_matrix/overlay_factory.h"
#include "feature_matrix/document_factory.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/config_source/source_stack.h"

#include <map>
#include <set>
#include <string>
#include <utility>
#include <iterator>
#include <algorithm>

namespace nucleus::feature_matrix {

using placed_values = std::multiset<std::pair<std::string, std::string>>;

// A keyed merge may renumber the routes, so a keyed route is placed by its identifier instead of its ordinal.
inline placed_values placed_values_of(const cell &at, const entries &values)
{
    std::map<std::string, std::string> placed_at;
    for(const auto &[path, value] : values)
        if(const std::string route = route_of(at, path); keyed(at) && path == route + "/id")
            placed_at.emplace(route, route_collection(at) + "[" + value + "]");
    placed_values placed;
    for(const auto &[path, value] : values)
    {
        const std::string route = route_of(at, path);
        const auto        found = placed_at.find(route);
        placed.emplace(found == placed_at.end() ? path : found->second + path.substr(route.size()), value);
    }
    return placed;
}

inline entries stored_entries(const config &loaded)
{
    entries values;
    for(const std::string &key : loaded.keys())
        values.emplace_back(key, loaded.get(key).value_or("(no value)"));
    return values;
}

inline placed_values missing_from(const placed_values &present, const placed_values &wanted)
{
    placed_values missing;
    std::ranges::set_difference(wanted, present, std::inserter(missing, missing.end()));
    return missing;
}

inline std::string listing(const placed_values &values)
{
    std::string text;
    for(const auto &[path, value] : values)
        text += " " + path + "=" + value;
    return text;
}

// The fields lead the reason, because their names are the same in every cell that loses them the same way.
inline verdict same_placed_values(const cell &at, const placed_values &supplied, const placed_values &stored)
{
    const placed_values lost  = missing_from(stored, supplied);
    const placed_values added = missing_from(supplied, stored);
    if(lost.empty() && added.empty())
        return holds();
    std::set<std::string> fields;
    for(const placed_values &values : {lost, added})
        for(const auto &[path, value] : values)
        {
            const std::string route = route_of(at, path);
            fields.insert(route.empty() ? path : path.substr(route.size() + 1));
        }
    std::string named;
    for(const std::string &field : fields)
        named += " " + field;
    return violated("differs in" + named + ": lost" + listing(lost) + "; not supplied" + listing(added));
}

inline bool overlay_stands_alone(const cell &at)
{
    return at.overlay == overlay_kind::indexed || at.overlay == overlay_kind::unindexed || at.overlay == overlay_kind::whole;
}

// A plain-ordinal patch and a nested write are fragments, so those cells judge the document beneath them.
inline load_result load_one_layer(const cell &at, const config_space &space)
{
    if(at.overlay == overlay_kind::whole)
        return load_config(space, source_stack{}, document_options(at, {whole_document(at)}));
    if(overlay_stands_alone(at))
        return load_config(space, overlay_stack(at, space));
    return load_config(space, source_stack{}, document_options(at, {base_document(at)}));
}

inline verdict conserves_values(const cell &at)
{
    const expected<config_space, error> space = space_of(at);
    if(!space)
        return refused(outcome::refused_schema, space.error());
    const load_result loaded = load_one_layer(at, *space);
    if(!loaded)
        return refused(outcome::refused_load, loaded.error());
    const entries supplied = overlay_stands_alone(at) ? overlay_entries(at) : base_document(at).values;
    return same_placed_values(at, placed_values_of(at, supplied), placed_values_of(at, stored_entries(*loaded)));
}

}

#endif
