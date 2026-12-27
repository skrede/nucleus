#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_DOCUMENT_FACTORY_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_DOCUMENT_FACTORY_H

#include "feature_matrix/axes.h"
#include "feature_matrix/schema_factory.h"

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <algorithm>

namespace nucleus::feature_matrix {

// Paths carry explicit ordinals. A value names the layer and the route that supply it; only an identifier and
// a strain name that have to match across layers are repeated.
using entries = std::vector<std::pair<std::string, std::string>>;

// An empty strain leaves the server anonymous.
struct document
{
    std::string path;
    std::string strain;
    bool        reopens;
    entries     values;
};

inline std::string space_name(const cell &at)
{
    return at.place == anchor_place::root ? "site" : "";
}

inline std::string route_collection(const cell &at)
{
    return joined(route_parent(at) + (at.place == anchor_place::under_repeated ? "[0]" : ""), "route");
}

inline std::string route_path(const cell &at, std::uint32_t ordinal)
{
    return route_collection(at) + "[" + std::to_string(ordinal) + "]";
}

// Empty for a path outside every route.
inline std::string route_of(const cell &at, const std::string &path)
{
    const std::string any_route = route_collection(at) + "[";
    return path.starts_with(any_route) ? path.substr(0, path.find(']', any_route.size()) + 1) : "";
}

inline entries route_entries(const cell &at, std::uint32_t ordinal, const std::string &id, const std::string &layer)
{
    const std::string route = route_path(at, ordinal);
    const std::string tag   = layer + "-" + id;
    entries           values{{route + "/id", id}, {route + "/port", tag + "-port"}};
    if(at.leaf == leaf_shape::scalar)
        values.emplace_back(route + "/hop", tag + "-hop");
    if(at.leaf == leaf_shape::repeated_leaf)
        values.insert(values.end(), {{route + "/hop[0]", tag + "-hop0"}, {route + "/hop[1]", tag + "-hop1"}});
    if(at.leaf != leaf_shape::container)
        return values;
    for(const std::string hop : {"0", "1"})
    {
        values.emplace_back(route + "/hop[" + hop + "]/host", tag + "-host" + hop);
        values.emplace_back(route + "/hop[" + hop + "]/via", tag + "-via" + hop);
    }
    return values;
}

inline document document_of(const cell &at, const std::string &layer, const std::string &strain, const std::vector<std::string> &ids)
{
    document made{layer + ".xml", strain, false, {{"cluster/motd", layer + "-motd"}}};
    if(!strain.empty())
        made.values.emplace_back("cluster/server/name", strain);
    if(strained(at))
        made.values.emplace_back("cluster/server/limit", layer + "-limit");
    if(at.place == anchor_place::under_repeated)
        made.values.emplace_back(route_parent(at) + "[0]/label", layer + "-label");
    for(std::size_t ordinal = 0; ordinal < ids.size(); ++ordinal)
        for(auto &value : route_entries(at, static_cast<std::uint32_t>(ordinal), ids[ordinal], layer))
            made.values.push_back(std::move(value));
    return made;
}

inline document base_document(const cell &at)
{
    return document_of(at, "base", strained(at) ? "primary" : "", {"a", "b"});
}

// Reopens the selected strain above the layer that defines it. For the policy that freezes at the next strain it
// also introduces that strain, spelled server[1] because the ordinal of a container only separates siblings here.
inline document derived_document(const cell &at)
{
    document made = document_of(at, "derived", "primary", {"c"});
    made.reopens  = true;
    if(at.strain == strain_kind::until_next)
    {
        const auto outside = std::ranges::find_if(made.values, [](const auto &value)
                                                  { return !value.first.starts_with("cluster/"); });
        made.values.insert(outside, {{"cluster/server[1]/name", "rival"}, {"cluster/server[1]/limit", "rival-limit"}});
    }
    return made;
}

inline std::vector<std::string> steps_of(const std::string &path)
{
    std::vector<std::string> steps;
    for(std::size_t begin = 0; begin <= path.size();)
    {
        const std::size_t end = std::min(path.find('/', begin), path.size());
        steps.push_back(path.substr(begin, end - begin));
        begin = end + 1;
    }
    return steps;
}

inline std::string tag_of(const std::string &step)
{
    return step.substr(0, step.find('['));
}

inline void close_to(std::vector<std::string> &open, std::size_t depth, std::string &text)
{
    for(; open.size() > depth; open.pop_back())
        text += "</" + tag_of(open.back()) + ">";
}

inline std::string document_text(const cell &at, const document &source)
{
    const std::string        envelope = space_name(at);
    std::string              text     = envelope.empty() ? "" : "<" + envelope + ">";
    std::vector<std::string> open;
    for(const auto &[path, value] : source.values)
    {
        const std::vector<std::string> steps  = steps_of(path);
        const auto                     shared = std::ranges::mismatch(open, steps).in1 - open.begin();
        close_to(open, static_cast<std::size_t>(shared), text);
        for(std::size_t depth = open.size(); depth < steps.size(); ++depth)
        {
            text += "<" + tag_of(steps[depth]) + (source.reopens && steps[depth] == "server" ? " extend=\"narrow\">" : ">");
            open.push_back(steps[depth]);
        }
        text += value;
    }
    close_to(open, 0, text);
    return envelope.empty() ? text : text + "</" + envelope + ">";
}

}

#endif
