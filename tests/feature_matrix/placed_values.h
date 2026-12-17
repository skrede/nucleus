#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_PLACED_VALUES_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_PLACED_VALUES_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/document_factory.h"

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

inline std::string field_of(const cell &at, const std::string &path)
{
    const std::string route = route_of(at, path);
    return route.empty() ? path : path.substr(route.size() + 1);
}

// The field that supplied the value, with its whole path if it is outside the route that now holds the value.
inline std::string supplier_of(const cell &at, const std::string &path, const std::string &value, const placed_values &supplied)
{
    const auto found = std::ranges::find(supplied, value, &placed_values::value_type::second);
    if(found == supplied.end())
        return "nowhere";
    return route_of(at, found->first) == route_of(at, path) ? field_of(at, found->first) : found->first;
}

// The fields lead the reason, because their names are the same in every cell that loses them the same way.
inline verdict same_placed_values(const cell &at, const placed_values &supplied, const placed_values &stored)
{
    const placed_values lost  = missing_from(stored, supplied);
    const placed_values added = missing_from(supplied, stored);
    if(lost.empty() && added.empty())
        return holds();
    std::set<std::string> fields;
    for(const auto &[path, value] : lost)
        fields.insert(field_of(at, path));
    for(const auto &[path, value] : added)
        fields.insert(field_of(at, path) + " from " + supplier_of(at, path, value, supplied));
    std::string named;
    for(const std::string &field : fields)
        named += (named.empty() ? " " : ", ") + field;
    return violated("differs in" + named + ": lost" + listing(lost) + "; not supplied" + listing(added));
}

}

#endif
