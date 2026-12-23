#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_ROUND_TRIP_ROUND_TRIP_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_ROUND_TRIP_ROUND_TRIP_H

#include "feature_matrix/round_trip/artifact.h"

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/cell_load.h"
#include "feature_matrix/schema_factory.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/keyspace/provenance.h"

#include <set>
#include <string>
#include <vector>
#include <cstddef>

namespace nucleus::feature_matrix {

inline std::string value_text(const config &loaded, const std::string &key)
{
    const auto value = loaded.get(key);
    return value ? "'" + *value + "'" : "nothing";
}

inline verdict same_content(const config &original, const config &reloaded)
{
    const std::vector<std::string> kept    = original.keys();
    const std::vector<std::string> arrived = reloaded.keys();
    std::set<std::string>          keys(kept.begin(), kept.end());
    keys.insert(arrived.begin(), arrived.end());
    for(const std::string &key : keys)
        if(original.get(key) != reloaded.get(key))
            return violated(key + " held " + value_text(original, key) + " and reloads as " + value_text(reloaded, key));
    return holds();
}

// An instance keeps its own origin for a restated name, which the documents alone give it.
inline bool comes_from(const cell &at, const std::string &key, const origin &written, const std::string &flags)
{
    if(strained(at) && key == "cluster/server/name")
        return written.inheritance_layer.has_value();
    return written.layer == flags;
}

// The flags replay over the layers they restate, so a key without a flag still reloads, only from another layer.
inline verdict restated_by_flags(const cell &at, const std::string &artifact, const config &reloaded)
{
    const std::string flags = at.overlay == overlay_kind::no_overlay ? "stack[0]" : "stack[1]";
    for(const std::string &key : reloaded.keys())
        if(!comes_from(at, key, *reloaded.provenance_of(key), flags))
            return violated(key + " comes from " + reloaded.provenance_of(key)->layer);
    const std::size_t written = lines_of(artifact).size();
    const std::size_t wanted  = reloaded.keys().size();
    return written == wanted ? holds() : violated(std::to_string(written) + " flags for " + std::to_string(wanted) + " keys");
}

inline verdict survives_the_round_trip(const cell &at)
{
    const expected<config_space, error> space = space_of(at);
    if(!space)
        return refused(outcome::refused_schema, space.error());
    const load_result loaded = load_cell(at, *space);
    if(!loaded)
        return refused(outcome::refused_load, loaded.error());
    const expected<std::string, error> artifact = emit_artifact(at, *loaded, *space);
    if(!artifact)
        return refused(outcome::refused_emit, artifact.error());
    const load_result reloaded = reload_artifact(at, *artifact, *space);
    if(!reloaded)
        return refused(outcome::refused_reload, reloaded.error());
    const verdict content = same_content(*loaded, *reloaded);
    if(content.result != outcome::holds || at.artifact != artifact_kind::argv)
        return content;
    return restated_by_flags(at, *artifact, *reloaded);
}

}

#endif
