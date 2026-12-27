#ifndef HPP_GUARD_NUCLEUS_XML_SHAPE_RULE_H
#define HPP_GUARD_NUCLEUS_XML_SHAPE_RULE_H

#include "xml_reader.h"
#include "element_shape.h"
#include "reader_faults.h"
#include "text_position.h"

#include "nucleus/expected.h"

#include "nucleus/config_source/config_source.h"

#include "nucleus/schema/projection.h"

#include "nucleus/keyspace/canonical_path.h"

#include <pugixml.hpp>

#include <string>
#include <cstddef>
#include <algorithm>
#include <string_view>

namespace nucleus::xml {

// The walk recurses once for each level, so without a cap the document would choose the depth of the stack.
inline constexpr std::size_t max_element_depth = 64;

// Each entry holds its whole path, so without a cap a long name would take memory that grows with the square of the document.
inline constexpr std::size_t max_path_length = 4096;

inline expected<void, config_source_error> check_path_length(const document_arena &arena, const pugi::xml_node &element, std::string_view path)
{
    if(path.size() <= max_path_length)
        return {};
    const auto continuing = static_cast<std::size_t>(std::ranges::count_if(path, continues_character));
    if(path.size() - continuing <= max_path_length)
        return {};
    return unexpected(path_too_long(max_path_length, arena.place(document_arena::offset_of(element))));
}

// The walk reads the attributes and the children of an element, never its own text, so text here would be lost.
inline config_source_error text_beside_the_fields(const document_arena &arena, const pugi::xml_node &element, std::string_view path)
{
    const std::string place = arena.place(document_arena::offset_of(element));
    if(!is_bare(element))
        return mixed_content(element.name(), has_element_child(element) ? "child elements" : "attributes", place);
    return path.empty() ? text_in_named_root(element.name(), place) : text_in_container(path, place);
}

inline bool is_empty_instance(const schema_projection &projection, const pugi::xml_node &element, std::string_view path)
{
    return is_bare(element) && projection.is_repeated_container(projection.canonical(path).declared);
}

inline expected<void, config_source_error>
check_shape(const document_arena &arena, const schema_projection &projection, const pugi::xml_node &element, std::string_view path, std::size_t depth)
{
    if(depth > max_element_depth)
        return unexpected(nested_too_deep(max_element_depth, path, arena.place(document_arena::offset_of(element))));
    if(has_text_content(element))
        return unexpected(text_beside_the_fields(arena, element, path));
    if(is_empty_instance(projection, element, path))
        return unexpected(empty_repeated_element(path, arena.place(document_arena::offset_of(element))));
    return {};
}

}

#endif
