#ifndef HPP_GUARD_NUCLEUS_XML_MISPLACED_DECLARATION_H
#define HPP_GUARD_NUCLEUS_XML_MISPLACED_DECLARATION_H

#include "doctype.h"
#include "formatting.h"
#include "xml_grammar.h"
#include "text_position.h"
#include "declared_encoding.h"

#include <pugixml.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace nucleus::xml {

// XML 1.0, PITarget: https://www.w3.org/TR/xml/#NT-PITarget. The name `xml` is reserved in any case. Like the parser, this
// takes every character above U+007F for a part of the name.
inline bool is_declaration(std::string_view markup)
{
    constexpr std::string_view start = "<?xml";
    if(!equal_in_any_case(markup.substr(0, start.size()), start))
        return false;
    const std::uint32_t next = markup.size() == start.size() ? 0 : static_cast<std::uint8_t>(markup[start.size()]);
    return next <= 0x7F && !in_ranges(xml_name_start_ranges, next) && !in_ranges(xml_name_extra_ranges, next);
}

// `text` starts with a '<' outside a DOCTYPE. In a tag a '>' inside a quoted value ends nothing.
inline std::size_t length_of_markup(std::string_view text)
{
    if(text.starts_with("<![CDATA["))
        return text.find("]]>");
    std::size_t length = length_of_part(text);
    if(length > 1)
        return length;
    while(length < text.size() && text[length] != '>')
        length += length_of_part(text.substr(length));
    return length;
}

// Stops at the next DOCTYPE. Behind the markup that is skipped, every '<' starts markup again.
inline std::optional<std::size_t> declaration_in_content(std::string_view text, std::size_t offset)
{
    for(offset = text.find('<', offset); offset != std::string_view::npos; offset = text.find('<', offset))
    {
        const std::string_view markup = text.substr(offset);
        if(is_declaration(markup))
            return offset;
        if(markup.starts_with("<!DOCTYPE"))
            return std::nullopt;
        offset += length_of_markup(markup);
    }
    return std::nullopt;
}

inline std::optional<std::size_t> declaration_in_doctype(std::string_view text, std::size_t offset)
{
    for(; offset < text.size(); offset += length_of_part(text.substr(offset)))
        if(is_declaration(text.substr(offset)))
            return offset;
    return std::nullopt;
}

// The place behind the declaration that the reader follows, or the start of the text.
inline std::size_t end_of_leading_declaration(std::string_view text)
{
    const std::size_t      mark   = text.starts_with(utf8_byte_order_mark) ? utf8_byte_order_mark.size() : 0;
    const std::string_view markup = without_leading(text.substr(mark), white_space);
    if(!markup.starts_with("<?xml") || !is_declaration(markup))
        return mark;
    return text.size() - markup.size() + length_of_part(markup);
}

// XML 1.0, prolog: https://www.w3.org/TR/xml/#NT-prolog. `document` is the result of a parse of `text` that succeeded and
// kept every DOCTYPE, so it knows where each of them ends.
inline std::optional<std::size_t> misplaced_declaration(std::string_view text, const pugi::xml_document &document)
{
    std::size_t offset = end_of_leading_declaration(text);
    for(const pugi::xml_node &node : document.children())
    {
        if(node.type() != pugi::node_doctype)
            continue;
        if(const auto before = declaration_in_content(text, offset))
            return before;
        const auto start = static_cast<std::size_t>(node.offset_debug());
        offset           = start + std::string_view(node.value()).size();
        if(const auto inside = declaration_in_doctype(text.substr(0, offset), start))
            return inside;
    }
    return declaration_in_content(text, offset);
}

}

#endif
