#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SINGLE_LAYER_SINGLE_LAYER_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SINGLE_LAYER_SINGLE_LAYER_H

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

#include "nucleus/keyspace/provenance.h"

#include <map>
#include <string>
#include <cstddef>

namespace nucleus::feature_matrix {

// docs/api-using.md: "a layer setting cluster/node[1]/route[0]/target replaces route[0] wholly and leaves both route[1]
// and the rest of node[1] in place". Judging a nested keyed collection as part of the instance that encloses it
// contradicts that for these cells, so they have no verdict.
inline bool writes_only_the_nested_keyed_collection(const cell &at)
{
    const bool writes_routes_alone = at.overlay == overlay_kind::indexed || at.overlay == overlay_kind::unindexed ||
            at.overlay == overlay_kind::nested_only;
    return keyed(at) && at.place == anchor_place::under_repeated && writes_routes_alone;
}

// The innermost indexed instance, except that a keyed route is one unit with everything beneath it and belongs to the
// ordinal instance that encloses it, if there is one. Empty for a key outside every instance.
inline std::string replacement_unit(const cell &at, const std::string &key)
{
    const std::string route = route_of(at, key);
    if(keyed(at) && !route.empty())
        return at.place == anchor_place::under_repeated ? route.substr(0, route.rfind('/')) : route;
    const std::size_t end = key.rfind("]/");
    return end == std::string::npos ? "" : key.substr(0, end + 1);
}

// A plain-ordinal flag patches one field of an instance by design.
inline bool patched_by_flag(const cell &at, const std::string &value)
{
    return at.overlay == overlay_kind::plain_ordinal && value == overlay_entries(at).front().second;
}

using layers_by_rank = std::map<std::size_t, std::string>;

inline std::map<std::string, layers_by_rank> layers_of_units(const cell &at, const config &loaded)
{
    std::map<std::string, layers_by_rank> units;
    for(const std::string &key : loaded.keys())
    {
        const std::string unit = replacement_unit(at, key);
        if(unit.empty() || patched_by_flag(at, loaded.get(key).value_or("")))
            continue;
        const origin &source = *loaded.provenance_of(key);
        units[unit].emplace(source.rank, source.layer);
    }
    return units;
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

inline verdict takes_each_instance_from_one_layer(const cell &at)
{
    const expected<config_space, error> space = space_of(at);
    if(!space)
        return refused(outcome::refused_schema, space.error());
    const load_result loaded = load_cell(at, *space);
    if(!loaded)
        return refused(outcome::refused_load, loaded.error());
    const std::map<std::string, layers_by_rank> units = layers_of_units(at, *loaded);
    return units.empty() ? violated("no instance was loaded") : mixed_units(units);
}

}

#endif
