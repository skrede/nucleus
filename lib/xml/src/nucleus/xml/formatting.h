#ifndef HPP_GUARD_NUCLEUS_XML_FORMATTING_H
#define HPP_GUARD_NUCLEUS_XML_FORMATTING_H

#include "element_shape.h"

#include <pugixml.hpp>

#include <string_view>

namespace nucleus::xml {

inline constexpr std::string_view white_space = " \t\r\n";

// Right only before the references are decoded: `&#32;` belongs to the value.
inline bool is_raw_white_space(const pugi::xml_node &node)
{
    return node.type() == pugi::node_pcdata && std::string_view(node.value()).find_first_not_of(white_space) == std::string_view::npos;
}

// White space before the first and behind the last piece of a value only lays out the document; between two pieces it belongs
// to the value.
inline void drop_formatting(pugi::xml_node element)
{
    const auto drop_until_piece = [&element](pugi::xml_node node, auto following)
    {
        while(node && (!is_value_node(node) || is_raw_white_space(node)))
        {
            const pugi::xml_node next = following(node);
            if(is_value_node(node))
                element.remove_child(node);
            node = next;
        }
    };
    drop_until_piece(element.first_child(), [](const pugi::xml_node &node)
                     { return node.next_sibling(); });
    drop_until_piece(element.last_child(), [](const pugi::xml_node &node)
                     { return node.previous_sibling(); });
}

}

#endif
