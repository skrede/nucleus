#ifndef HPP_GUARD_NUCLEUS_XML_DECLARED_ENCODING_H
#define HPP_GUARD_NUCLEUS_XML_DECLARED_ENCODING_H

#include "formatting.h"
#include "opaque_part.h"
#include "xml_grammar.h"
#include "document_text.h"
#include "text_position.h"

#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/utility/escaped_text.h"

#include <pugixml.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <algorithm>
#include <string_view>

namespace nucleus::xml {

inline std::string_view without_leading(std::string_view text, std::string_view characters)
{
    return text.substr(std::min(text.find_first_not_of(characters), text.size()));
}

// Compared without a locale.
inline bool equal_in_any_case(std::string_view text, std::string_view lower_case)
{
    return std::ranges::equal(text, lower_case, {}, [](char c)
                              { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; });
}

inline constexpr std::string_view instruction_start = "<?";

// XML 1.0, PITarget: https://www.w3.org/TR/xml/#NT-PITarget. `markup` starts as an instruction does.
inline std::string_view instruction_name(std::string_view markup)
{
    const std::string_view text = markup.substr(instruction_start.size());
    const auto             end  = std::ranges::find_if(text, [](char c)
                                                       { return !starts_name(c) && !in_ranges(xml_name_extra_ranges, static_cast<std::uint8_t>(c)); });
    return text.substr(0, static_cast<std::size_t>(end - text.begin()));
}

// The name `xml` is reserved in any case.
inline bool is_declaration(std::string_view markup)
{
    return markup.starts_with(instruction_start) && equal_in_any_case(instruction_name(markup), "xml");
}

inline constexpr std::string_view declaration_delimiters = " \t\r\n=\"'";

// Takes the value behind a name from the front of `text`. A value without quotes or without '=' before its quotes is read
// too, so that an encoding does not pass unseen. A quotation mark that nothing closes stays in the text.
inline std::string_view take_declared_value(std::string_view &text)
{
    text                = without_leading(text, white_space);
    const bool assigned = text.starts_with('=');
    if(assigned)
        text = without_leading(text.substr(1), white_space);
    if(text.starts_with('"') || text.starts_with('\''))
    {
        const std::size_t end = text.find(text.front(), 1);
        if(end == std::string_view::npos)
            return {};
        const std::string_view quoted = text.substr(1, end - 1);
        text.remove_prefix(end + 1);
        return quoted;
    }
    const std::string_view bare = assigned ? text.substr(0, text.find_first_of(declaration_delimiters)) : std::string_view();
    text.remove_prefix(bare.size());
    return bare;
}

// XML 1.0, XMLDecl: https://www.w3.org/TR/xml/#NT-XMLDecl. `text` is what stands between '<?xml' and '?>'. The error is the
// first part that is none of the three, the second of one name, or a value that could hold another part.
inline expected<std::optional<std::string_view>, std::string_view> encoding_in_declaration(std::string_view text)
{
    std::vector<std::string_view>   names{"version", "encoding", "standalone"};
    std::optional<std::string_view> encoding;
    for(text = without_leading(text, white_space); !text.empty(); text = without_leading(text, white_space))
    {
        const std::string_view name = text.substr(0, text.find_first_of(declaration_delimiters));
        if(std::erase(names, name) == 0)
            return unexpected(name.empty() ? text.substr(0, 1) : name);
        text.remove_prefix(name.size());
        const std::string_view value = take_declared_value(text);
        if(name == "encoding")
            encoding = value;
        else if(value.find_first_of(declaration_delimiters) != std::string_view::npos)
            return unexpected(value);
    }
    return encoding;
}

// XML allows no white space before the declaration, but one there still tells how the bytes after it are meant. The parser
// refuses a declaration without an end.
inline expected<std::optional<std::string_view>, std::string_view> declared_encoding(std::string_view text)
{
    constexpr std::string_view start = "<?xml";
    text                             = without_leading(text, white_space);
    if(!text.starts_with(start) || !is_declaration(text))
        return std::optional<std::string_view>{};
    const std::size_t end = text.find("?>");
    if(end == std::string_view::npos)
        return std::optional<std::string_view>{};
    return encoding_in_declaration(text.substr(start.size(), end - start.size()));
}

inline std::optional<unit_layout> wide_layout(pugi::xml_encoding encoding)
{
    if(encoding == pugi::encoding_utf16_le || encoding == pugi::encoding_utf16_be)
        return unit_layout{2, encoding == pugi::encoding_utf16_be};
    if(encoding == pugi::encoding_utf32_le || encoding == pugi::encoding_utf32_be)
        return unit_layout{4, encoding == pugi::encoding_utf32_be};
    return std::nullopt;
}

inline expected<std::optional<unit_layout>, text_fault> layout_of_ascii(std::string_view text, std::size_t start, const std::string &reason)
{
    for(std::size_t offset = start; offset < text.size(); ++offset)
        if(static_cast<std::uint8_t>(text[offset]) > 0x7F)
            return unexpected(text_fault{offset, "a byte above 0x7F cannot be read" + reason});
    return std::optional<unit_layout>{};
}

// How the bytes of a document are read, or nullopt for UTF-8. Names of encodings ignore case, as in
// https://www.w3.org/TR/xml/#charencoding. A byte order mark outweighs a declared latin1.
inline expected<std::optional<unit_layout>, text_fault> document_layout(std::string_view text, pugi::xml_encoding detected)
{
    if(const std::optional<unit_layout> wide = wide_layout(detected))
        return wide;
    const std::size_t start = text.starts_with(utf8_byte_order_mark) ? utf8_byte_order_mark.size() : 0;
    const auto        found = declared_encoding(text.substr(start));
    if(!found)
        return layout_of_ascii(text, start, nucleus::format(", because the XML declaration is malformed at '{}'; correct it to hold 'version', 'encoding' and 'standalone' alone, each at most once", escaped_text(found.error())));
    const std::optional<std::string_view> &name = *found;
    if(!name || equal_in_any_case(*name, "utf-8") || equal_in_any_case(*name, "utf8"))
        return std::optional<unit_layout>{};
    if(equal_in_any_case(*name, "iso-8859-1") || equal_in_any_case(*name, "latin1"))
        return start == 0 ? std::optional(unit_layout{1, false}) : std::nullopt;
    return layout_of_ascii(text, start, nucleus::format(" in the declared encoding '{}'; save the document as UTF-8", escaped_text(*name)));
}

}

#endif
