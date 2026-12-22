#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SINGLE_LAYER_SINGLE_LAYER_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SINGLE_LAYER_SINGLE_LAYER_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/cell_load.h"
#include "feature_matrix/placed_values.h"
#include "feature_matrix/schema_factory.h"
#include "feature_matrix/overlay_factory.h"
#include "feature_matrix/document_factory.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/keyspace/provenance.h"

#include <map>
#include <set>
#include <string>
#include <vector>
#include <cstddef>

namespace nucleus::feature_matrix {

// A value that a layer supplied, with the rank and the label of that layer.
struct supplied_value
{
    std::string key;
    std::size_t rank;
    std::string layer;
};

using routes = std::set<std::string>;

// docs/api-using.md: what a layer replaces is the innermost instance the addressed path names. A route that an overlay writes into
// is replaced apart from its node, unless the overlay supplies the node whole.
inline routes replaced_alone(const cell &at, const std::vector<supplied_value> &supplied)
{
    routes alone;
    if(strained(at) && !whole_instances(at))
        for(const supplied_value &each : supplied)
            if(each.layer == "stack[0]")
                alone.insert(route_of(at, each.key));
    return alone;
}

// The innermost indexed instance, except that a keyed route is one unit with everything beneath it and belongs to the
// enclosing ordinal instance when a layer above the base, a whole overlay or a strain's derived document, writes that
// instance itself. Empty for a key outside every instance.
inline std::string replacement_unit(const cell &at, const std::string &key, const routes &alone)
{
    const std::string route         = route_of(at, key);
    const bool        node_replaced = at.place == anchor_place::under_repeated && (whole_instances(at) || strained(at)) && !alone.contains(route);
    if(keyed(at) && !route.empty())
        return node_replaced ? route.substr(0, route.rfind('/')) : route;
    const std::size_t end = key.rfind("]/");
    return end == std::string::npos ? "" : key.substr(0, end + 1);
}

// A plain-ordinal flag patches one field of an instance by design.
inline bool patched_by_flag(const cell &at, const std::string &value)
{
    return at.overlay == overlay_kind::plain_ordinal && value == overlay_entries(at).front().second;
}

using layers_by_rank = std::map<std::size_t, std::string>;

inline std::map<std::string, layers_by_rank> layers_of_units(const cell &at, const std::vector<supplied_value> &supplied)
{
    const routes                          alone = replaced_alone(at, supplied);
    std::map<std::string, layers_by_rank> units;
    for(const auto &[key, rank, layer] : supplied)
        if(const std::string unit = replacement_unit(at, key, alone); !unit.empty())
            units[unit].emplace(rank, layer);
    return units;
}

inline std::vector<supplied_value> supplied_values(const cell &at, const config &loaded)
{
    std::vector<supplied_value> supplied;
    for(const std::string &key : loaded.keys())
        if(!patched_by_flag(at, loaded.get(key).value_or("")))
            supplied.push_back({key, loaded.provenance_of(key)->rank, loaded.provenance_of(key)->layer});
    return supplied;
}

inline std::string joined_layers(const layers_by_rank &layers)
{
    std::string text;
    for(const auto &[rank, layer] : layers)
        text += (text.empty() ? "" : " + ") + layer;
    return text;
}

inline verdict mixed_units(const std::map<std::string, layers_by_rank> &units)
{
    std::size_t count = 0;
    std::string mixed;
    for(const auto &[unit, layers] : units)
        if(layers.size() > 1)
        {
            ++count;
            mixed += " " + joined_layers(layers) + " in " + unit + ";";
        }
    return count == 0 ? holds() : violated(std::to_string(count) + " mixed:" + mixed);
}

// The overlay is the highest layer, so nothing may displace or change what it supplies.
inline verdict keeps_the_overlay(const cell &at, const config &loaded)
{
    entries kept;
    for(const std::string &key : loaded.keys())
        if(loaded.provenance_of(key)->layer == "stack[0]")
            kept.emplace_back(key, loaded.get(key).value_or("(no value)"));
    return same_placed_values(at, placed_values_of(at, overlay_entries(at)), placed_values_of(at, kept));
}

inline verdict takes_each_instance_from_one_layer(const cell &at)
{
    const expected<config_space, error> space = space_of(at);
    if(!space)
        return refused(outcome::refused_schema, space.error());
    const load_result loaded = load_cell(at, *space);
    if(!loaded)
        return refused(outcome::refused_load, loaded.error());
    if(verdict overlay = keeps_the_overlay(at, *loaded); overlay.result != outcome::holds)
        return overlay;
    const std::map<std::string, layers_by_rank> units = layers_of_units(at, supplied_values(at, *loaded));
    return units.empty() ? violated("no instance was loaded") : mixed_units(units);
}

}

#endif
