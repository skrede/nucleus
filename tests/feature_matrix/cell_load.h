#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_CELL_LOAD_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_CELL_LOAD_H

#include "feature_matrix/axes.h"
#include "feature_matrix/overlay_factory.h"
#include "feature_matrix/document_factory.h"

#include "nucleus/config_space.h"
#include "nucleus/strain_scope.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/argv/argv_source.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <map>
#include <string>
#include <vector>
#include <utility>

namespace nucleus::feature_matrix {

inline strain_scope_policy scope_policy(const cell &at)
{
    switch(at.strain)
    {
        case strain_kind::no_strain:
        case strain_kind::closed:     return strain_scope_policy::space_open_container_closed;
        case strain_kind::until_next: return strain_scope_policy::container_open_until_next_strain;
        case strain_kind::file_level: return strain_scope_policy::file_level;
    }
    return strain_scope_policy::space_open_container_closed;
}

inline source_handle document_source(const cell &at, std::string text)
{
    xml_source source = xml_source::from(xml_source_options::of_string(std::move(text)));
    source.with_space_name(space_name(at));
    return source_handle(std::move(source));
}

// The documents go from the lowest layer to the highest, and the lowest one names the selected strain.
inline load_options document_options(const cell &at, const std::vector<document> &documents)
{
    load_options                       options;
    std::map<std::string, std::string> texts;
    for(const document &each : documents)
    {
        options.document_paths.push_back(each.path);
        texts.emplace(each.path, document_text(at, each));
    }
    if(!documents.front().strain.empty())
        options.selection = documents.front().strain;
    options.scope         = scope_policy(at);
    options.make_document = [at, by_path = std::move(texts)](const std::string &path)
    { return document_source(at, by_path.at(path)); };
    return options;
}

inline load_options layered_options(const cell &at)
{
    if(!strained(at))
        return document_options(at, {base_document(at)});
    return document_options(at, {base_document(at), derived_document(at)});
}

inline source_handle overlay_source(const cell &at, const config_space &space)
{
    if(at.overlay == overlay_kind::whole)
        return document_source(at, document_text(at, whole_document(at)));
    entries values = overlay_entries(at);
    if(at.overlay == overlay_kind::plain_ordinal)
    {
        argv_source flags({plain_ordinal_flag(values.front().first, values.front().second)});
        flags.recognize_with(recognizer_of(space));
        return source_handle(std::move(flags));
    }
    if(at.overlay == overlay_kind::unindexed)
        for(auto &value : values)
            value.first = unindexed_path(at, std::move(value.first));
    return source_handle(runtime_source(std::move(values)));
}

inline source_stack overlay_stack(const cell &at, const config_space &space)
{
    source_stack stack;
    if(at.overlay != overlay_kind::no_overlay)
        stack.push_back(overlay_source(at, space));
    return stack;
}

inline load_result load_cell(const cell &at, const config_space &space)
{
    return load_config(space, overlay_stack(at, space), layered_options(at));
}

}

#endif
