#ifndef HPP_GUARD_NUCLEUS_XML_DECLARED_ENCODING_H
#define HPP_GUARD_NUCLEUS_XML_DECLARED_ENCODING_H

#include "formatting.h"
#include "document_text.h"
#include "text_position.h"

#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/utility/escaped_text.h"

#include <pugixml.hpp>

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

// `text` starts behind the name. A value without quotes is read too, so that a name in it does not pass unseen.
inline std::string_view pseudo_attribute_value(std::string_view text)
{
    text = without_leading(text, " \t\r\n=");
    if(text.starts_with('"') || text.starts_with('\''))
        return text.substr(1, text.find(text.front(), 1) - 1);
    return text.substr(0, text.find_first_of(white_space));
}

// XML 1.0, XMLDecl: https://www.w3.org/TR/xml/#NT-XMLDecl. XML allows no white space before it, but a declaration there still
// tells how the bytes after it are meant.
inline std::optional<std::string_view> declared_encoding(std::string_view text)
{
    constexpr std::string_view start = "<?xml";
    text                             = without_leading(text, white_space);
    if(!text.starts_with(start) || text.find_first_of(white_space) != start.size())
        return std::nullopt;
    std::string_view rest = text.substr(start.size(), text.find("?>") - start.size());
    while(!rest.empty())
    {
        const std::size_t end = std::min(rest.find_first_of(" \t\r\n=\"'"), rest.size());
        if(rest.substr(0, end) == "encoding")
            return pseudo_attribute_value(rest.substr(end));
        const bool        quoted = rest.substr(end).starts_with('"') || rest.substr(end).starts_with('\'');
        const std::size_t last   = quoted ? rest.find(rest[end], end + 1) : end;
        rest                     = last < rest.size() ? rest.substr(last + 1) : std::string_view();
    }
    return std::nullopt;
}

inline std::optional<unit_layout> wide_layout(pugi::xml_encoding encoding)
{
    if(encoding == pugi::encoding_utf16_le || encoding == pugi::encoding_utf16_be)
        return unit_layout{2, encoding == pugi::encoding_utf16_be};
    if(encoding == pugi::encoding_utf32_le || encoding == pugi::encoding_utf32_be)
        return unit_layout{4, encoding == pugi::encoding_utf32_be};
    return std::nullopt;
}

// How the bytes of a document are read, or nullopt for UTF-8. Names of encodings ignore case, as in
// https://www.w3.org/TR/xml/#charencoding. A byte order mark outweighs a declared latin1.
inline expected<std::optional<unit_layout>, text_fault> document_layout(std::string_view text, pugi::xml_encoding detected)
{
    if(const std::optional<unit_layout> wide = wide_layout(detected))
        return wide;
    const std::size_t start = text.starts_with(utf8_byte_order_mark) ? utf8_byte_order_mark.size() : 0;
    const auto        name  = declared_encoding(text.substr(start));
    if(!name || equal_in_any_case(*name, "utf-8") || equal_in_any_case(*name, "utf8"))
        return std::optional<unit_layout>{};
    if(equal_in_any_case(*name, "iso-8859-1") || equal_in_any_case(*name, "latin1"))
        return start == 0 ? std::optional(unit_layout{1, false}) : std::nullopt;
    for(std::size_t offset = start; offset < text.size(); ++offset)
        if(static_cast<std::uint8_t>(text[offset]) > 0x7F)
            return unexpected(text_fault{offset, nucleus::format("a byte above 0x7F cannot be read in the declared encoding '{}'; save the document as UTF-8", escaped_text(*name))});
    return std::optional<unit_layout>{};
}

}

#endif
