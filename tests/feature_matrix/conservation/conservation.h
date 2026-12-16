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

#include <set>
#include <string>
#include <iterator>
#include <algorithm>

namespace nucleus::feature_matrix {

using value_bag = std::multiset<std::string>;

inline std::string missing_from(const value_bag &bag, const value_bag &wanted)
{
    value_bag missing;
    std::ranges::set_difference(wanted, bag, std::inserter(missing, missing.end()));
    std::string text;
    for(const std::string &value : missing)
        text += " " + value;
    return text;
}

inline value_bag supplied_values(const entries &layer)
{
    value_bag values;
    for(const auto &[path, value] : layer)
        values.insert(value);
    return values;
}

inline value_bag stored_values(const config &loaded)
{
    value_bag values;
    for(const std::string &key : loaded.keys())
        values.insert(loaded.get(key).value_or("(no value at " + key + ")"));
    return values;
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
    const value_bag supplied = supplied_values(overlay_stands_alone(at) ? overlay_entries(at) : base_document(at).values);
    const value_bag stored   = stored_values(*loaded);
    if(stored == supplied)
        return holds();
    return violated("lost:" + missing_from(stored, supplied) + "; not supplied:" + missing_from(supplied, stored));
}

}

#endif
