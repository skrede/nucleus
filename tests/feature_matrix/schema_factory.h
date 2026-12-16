#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SCHEMA_FACTORY_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SCHEMA_FACTORY_H

#include "feature_matrix/axes.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include <string>
#include <vector>
#include <utility>
#include <iterator>
#include <algorithm>

namespace nucleus::feature_matrix {

inline std::string enclosing_path(const cell &at)
{
    return strained(at) ? "cluster/server" : "cluster";
}

inline std::string route_parent(const cell &at)
{
    switch(at.place)
    {
        case anchor_place::root:           return "";
        case anchor_place::nested:         return enclosing_path(at);
        case anchor_place::under_repeated: return enclosing_path(at) + "/node";
    }
    return "unknown";
}

inline std::string joined(const std::string &parent, const std::string &name)
{
    return parent.empty() ? name : parent + "/" + name;
}

inline anchor anchored_at(const std::string &path)
{
    return path.empty() ? anchor::root() : anchor::keyspace(path);
}

inline schema_element route_element(const cell &at)
{
    schema_element route = repeated_element("route", anchored_at(route_parent(at)));
    switch(at.mode)
    {
        case collection_mode::by_ordinal: return route;
        case collection_mode::unite:      return merging(std::move(route), merge_mode::unite);
        case collection_mode::by_key:     return merging(std::move(route), merge_mode::replace_by_key);
    }
    return route;
}

inline std::vector<schema_element> hop_elements(const cell &at, const std::string &route)
{
    const anchor under     = anchor::keyspace(route);
    const anchor under_hop = anchor::keyspace(route + "/hop");
    switch(at.leaf)
    {
        case leaf_shape::scalar:        return {element("hop", under)};
        case leaf_shape::repeated_leaf: return {repeated_element("hop", under)};
        case leaf_shape::container:     return {repeated_element("hop", under), element("host", under_hop), element("via", under_hop)};
    }
    return {};
}

inline std::vector<schema_element> elements_of(const cell &at)
{
    const anchor                enclosing = anchor::keyspace(enclosing_path(at));
    const std::string           route     = joined(route_parent(at), "route");
    std::vector<schema_element> elements{element("cluster", anchor::root()), element("motd", anchor::keyspace("cluster"))};
    if(strained(at))
    {
        elements.push_back(element("server", anchor::keyspace("cluster")));
        elements.push_back(primary_key_element("name", enclosing));
        elements.push_back(element("limit", enclosing));
    }
    if(at.place == anchor_place::under_repeated)
    {
        elements.push_back(repeated_element("node", enclosing));
        elements.push_back(element("label", anchor::keyspace(route_parent(at))));
    }
    elements.push_back(route_element(at));
    elements.push_back(element("id", anchor::keyspace(route)));
    elements.push_back(element("port", anchor::keyspace(route)));
    elements.push_back(enum_element("level", anchor::keyspace(route), {"low", "high"}));
    std::ranges::move(hop_elements(at, route), std::back_inserter(elements));
    return elements;
}

inline expected<config_space, error> space_of(const cell &at)
{
    config_space_builder builder;
    for(schema_element &each : elements_of(at))
        if(registration_result added = builder.register_element(std::move(each)); !added)
            return unexpected(added.error());
    if(!keyed(at))
        return builder.build();
    const registration_result grouped = builder.register_identity_group(
            identity_group("routes", anchored_at(route_parent(at))).members({"route"}).field("id"));
    if(!grouped)
        return unexpected(grouped.error());
    return builder.build();
}

}

#endif
