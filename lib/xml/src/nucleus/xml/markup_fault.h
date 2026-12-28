#ifndef HPP_GUARD_NUCLEUS_XML_MARKUP_FAULT_H
#define HPP_GUARD_NUCLEUS_XML_MARKUP_FAULT_H

#include "formatting.h"
#include "opaque_part.h"
#include "document_text.h"
#include "text_position.h"
#include "declared_encoding.h"

#include <pugixml.hpp>

#include <cstddef>
#include <optional>
#include <string_view>

namespace nucleus::xml {

// XML 1.0, Comment: https://www.w3.org/TR/xml/#NT-Comment. A comment that lacks its end reaches to that of the next one.
inline std::optional<text_fault> comment_fault(std::string_view comment)
{
    constexpr std::string_view start = "<!--";
    const std::size_t          found = comment.find("--", start.size());
    if(found == std::string_view::npos || comment.substr(found).starts_with("-->"))
        return std::nullopt;
    return text_fault{found, "'--' is not allowed inside a comment; end the comment before it with '-->', or write its text without '--'"};
}

// XML 1.0, PI: https://www.w3.org/TR/xml/#NT-PI
inline std::optional<text_fault> instruction_fault(std::string_view instruction)
{
    if(is_declaration(instruction))
        return text_fault{0, "an XML declaration may stand only at the start of the document, as '<?xml' in lower case"};
    const std::string_view name = instruction_name(instruction);
    if(name.empty() || !starts_name(name.front()))
        return text_fault{instruction_start.size(), "a processing instruction starts with '<?' and its name"};
    const std::size_t      end  = instruction_start.size() + name.size();
    const std::string_view rest = instruction.substr(end);
    if(rest.starts_with("?>") || (!rest.empty() && is_one_of(rest.front(), white_space)))
        return std::nullopt;
    return text_fault{end, "white space or '?>' has to follow the name of a processing instruction; one that ends in '>' reaches to the next '?>'"};
}

// The offset of the result is one in `text`.
inline std::optional<text_fault> fault_of_markup(std::string_view text, std::size_t offset)
{
    const std::string_view    markup = text.substr(offset);
    std::optional<text_fault> fault;
    if(markup.starts_with("<!--"))
        fault = comment_fault(markup);
    else if(markup.starts_with(instruction_start))
        fault = instruction_fault(markup);
    if(fault)
        fault->offset += offset;
    return fault;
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
inline std::optional<text_fault> fault_in_content(std::string_view text, std::size_t offset)
{
    for(offset = text.find('<', offset); offset != std::string_view::npos; offset = text.find('<', offset))
    {
        const std::string_view markup = text.substr(offset);
        if(auto fault = fault_of_markup(text, offset))
            return fault;
        if(markup.starts_with("<!DOCTYPE"))
            return std::nullopt;
        offset += length_of_markup(markup);
    }
    return std::nullopt;
}

inline std::optional<text_fault> fault_in_doctype(std::string_view text, std::size_t offset)
{
    for(; offset < text.size(); offset += length_of_part(text.substr(offset)))
        if(auto fault = fault_of_markup(text, offset))
            return fault;
    return std::nullopt;
}

// The declaration that the reader follows, or an empty part at the start of the text.
inline std::string_view leading_declaration(std::string_view text)
{
    if(text.starts_with(utf8_byte_order_mark))
        text.remove_prefix(utf8_byte_order_mark.size());
    const std::string_view markup = without_leading(text, white_space);
    if(!markup.starts_with("<?xml") || !is_declaration(markup))
        return text.substr(0, 0);
    return markup.substr(0, length_of_part(markup));
}

inline std::optional<text_fault> fault_in_leading_declaration(std::string_view text)
{
    const std::string_view declaration = leading_declaration(text);
    const std::size_t      found       = declaration.find_first_of("<>", 1);
    if(found == std::string_view::npos || found + 1 == declaration.size())
        return std::nullopt;
    const auto start = static_cast<std::size_t>(declaration.data() - text.data());
    return text_fault{start + found, "'<' and '>' are not allowed inside an XML declaration, which ends in '?>'"};
}

// The first markup outside a tag by which the parser could take content for a comment or an instruction. XML 1.0, prolog:
// https://www.w3.org/TR/xml/#NT-prolog. `document` is the result of a parse of `text` that succeeded and kept every DOCTYPE,
// so it knows where each of them ends.
inline std::optional<text_fault> markup_fault(std::string_view text, const pugi::xml_document &document)
{
    if(auto fault = fault_in_leading_declaration(text))
        return fault;
    const std::string_view declaration = leading_declaration(text);
    auto                   offset      = static_cast<std::size_t>(declaration.data() + declaration.size() - text.data());
    for(const pugi::xml_node &node : document.children())
    {
        if(node.type() != pugi::node_doctype)
            continue;
        if(auto before = fault_in_content(text, offset))
            return before;
        const auto start = static_cast<std::size_t>(node.offset_debug());
        offset           = start + std::string_view(node.value()).size();
        if(auto inside = fault_in_doctype(text.substr(0, offset), start))
            return inside;
    }
    return fault_in_content(text, offset);
}

}

#endif
