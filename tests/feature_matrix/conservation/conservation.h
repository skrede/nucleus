#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_CONSERVATION_CONSERVATION_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_CONSERVATION_CONSERVATION_H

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

#include "nucleus/config_source/source_stack.h"

#include <string>

namespace nucleus::feature_matrix {

inline entries stored_entries(const config &loaded)
{
    entries values;
    for(const std::string &key : loaded.keys())
        values.emplace_back(key, loaded.get(key).value_or("(no value)"));
    return values;
}

inline bool overlay_stands_alone(const cell &at)
{
    return at.overlay == overlay_kind::indexed || at.overlay == overlay_kind::unindexed || at.overlay == overlay_kind::whole;
}

// A plain-ordinal patch and a nested write are fragments, so those cells judge the document beneath them.
inline load_result load_one_layer(const cell &at, const config_space &space)
{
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
