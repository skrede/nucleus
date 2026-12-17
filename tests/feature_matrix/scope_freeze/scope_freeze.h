#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SCOPE_FREEZE_SCOPE_FREEZE_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_SCOPE_FREEZE_SCOPE_FREEZE_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/cell_load.h"
#include "feature_matrix/schema_factory.h"
#include "feature_matrix/document_factory.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/keyspace/provenance.h"

#include "nucleus/config_source/source_stack.h"

#include <set>
#include <string>

namespace nucleus::feature_matrix {

// The scope policy table in docs/api-using.md. Where the container stays open until the next strain, the second
// document introduces that strain, so its entries sit at the layer that closes the container. The identity leaf is
// exempt because it names the layer that reopened the strain.
inline bool closed_to_the_second_document(const cell &at, const std::string &key)
{
    if(key == "cluster/server/name")
        return false;
    return at.strain == strain_kind::file_level || key.starts_with(enclosing_path(at) + "/");
}

inline std::set<std::string> intruding_keys(const cell &at, const config &loaded)
{
    const std::string     second_layer = "path:" + derived_document(at).path;
    std::set<std::string> intruding;
    for(const std::string &key : loaded.keys())
        if(closed_to_the_second_document(at, key) && loaded.provenance_of(key)->layer == second_layer)
            intruding.insert(key);
    return intruding;
}

// Judged by kind, so that a setting taken from the second document is not taken for one more route.
inline verdict intrusion(const cell &at, const std::set<std::string> &keys)
{
    std::string routes;
    std::string settings;
    for(const std::string &key : keys)
        (route_of(at, key).empty() ? settings : routes) += " " + key;
    if(!settings.empty())
        return violated("the second document gave settings:" + settings);
    return routes.empty() ? holds() : violated("the second document gave only routes:" + routes);
}

inline verdict obeys_the_scope_policy(const cell &at)
{
    const expected<config_space, error> space = space_of(at);
    if(!space)
        return refused(outcome::refused_schema, space.error());
    const load_result loaded = load_cell(at, *space);
    if(!loaded)
        return refused(outcome::refused_load, loaded.error());
    if(!loaded->contains("cluster/server/limit"))
        return violated("the strain lost the limit its defining layer gave it");
    return intrusion(at, intruding_keys(at, *loaded));
}

// The same document as the only one, so that it defines the strain instead of reopening it.
inline load_result load_second_document_alone(const cell &at, const config_space &space)
{
    document second = derived_document(at);
    second.reopens  = false;
    return load_config(space, source_stack{}, document_options(at, {second}));
}

}

#endif
