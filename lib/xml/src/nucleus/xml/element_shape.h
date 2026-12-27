#ifndef HPP_GUARD_NUCLEUS_XML_ELEMENT_SHAPE_H
#define HPP_GUARD_NUCLEUS_XML_ELEMENT_SHAPE_H

#include "nucleus/keyspace/value.h"

#include <pugixml.hpp>

#include <string>
#include <utility>
#include <optional>
#include <algorithm>
#include <string_view>

namespace nucleus::xml {

inline bool is_value_node(const pugi::xml_node &node)
{
    return node.type() == pugi::node_pcdata || node.type() == pugi::node_cdata;
}

inline bool has_element_child(const pugi::xml_node &node)
{
    return std::ranges::any_of(node.children(), [](const pugi::xml_node &child)
                               { return child.type() == pugi::node_element; });
}

// No formatting is left in a loaded document, so a piece counts whatever it holds: white space from a reference, or an empty
// CDATA section.
inline bool has_text_content(const pugi::xml_node &node)
{
    return std::ranges::any_of(node.children(), is_value_node);
}

inline bool is_bare(const pugi::xml_node &node)
{
    return node.attributes().empty() && !has_element_child(node);
}

// A comment or a CDATA boundary splits character data, and every piece belongs to the value. Only a split value is copied; any
// other is a view into the document.
inline value read_leaf_value(const pugi::xml_node &node)
{
    const pugi::xml_node first = node.first_child();
    if(!first || (first == node.last_child() && is_value_node(first)))
        return value::view(std::string_view(node.child_value()));

    std::string joined;
    for(const pugi::xml_node &child : node.children())
        if(is_value_node(child))
            joined.append(child.value());
    return value::owned(std::move(joined));
}

inline std::optional<value> key_from_child(const pugi::xml_node &node, const std::string &key_field)
{
    if(const pugi::xml_node child = node.child(key_field.c_str()); child && !has_element_child(child))
        return read_leaf_value(child);
    return std::nullopt;
}

// Without a value the instance is anonymous. A key that is given but empty is returned, for the caller to refuse.
inline std::optional<value> keyed_value(const pugi::xml_node &node, const std::string &key_field)
{
    if(const pugi::xml_attribute attribute = node.attribute(key_field.c_str()))
        return value::view(std::string_view(attribute.value()));
    return key_from_child(node, key_field);
}

}

#endif
