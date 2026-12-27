#ifndef HPP_GUARD_NUCLEUS_XML_DOCTYPE_H
#define HPP_GUARD_NUCLEUS_XML_DOCTYPE_H

#include "xml_grammar.h"
#include "document_text.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace nucleus::xml {

struct delimiter_pair
{
    std::string_view start;
    std::string_view end;
};

// What stands in a comment, a processing instruction or a literal is no markup of the DOCTYPE.
inline constexpr std::array<delimiter_pair, 4> opaque_parts{{{"<!--", "-->"}, {"<?", "?>"}, {"\"", "\""}, {"'", "'"}}};

// `text` is not empty. A part that never ends takes the rest of the text.
inline std::size_t length_of_part(std::string_view text)
{
    for(const delimiter_pair &part : opaque_parts)
    {
        if(!text.starts_with(part.start))
            continue;
        const std::size_t end = text.find(part.end, part.start.size());
        return end == std::string_view::npos ? text.size() : end + part.end.size();
    }
    return 1;
}

// XML 1.0, PEReference: https://www.w3.org/TR/xml/#NT-PEReference. Like the parser, this takes every character above U+007F
// for a part of a name.
inline bool is_parameter_entity_reference(std::string_view text)
{
    if(text.size() < 2 || text.front() != '%')
        return false;
    const auto first = static_cast<std::uint8_t>(text[1]);
    return first > 0x7F || in_ranges(xml_name_start_ranges, first);
}

// The first markup in a DOCTYPE by which a document would lose a value without an error.
inline std::optional<text_fault> doctype_fault(std::string_view doctype)
{
    for(std::size_t offset = 0; offset < doctype.size(); offset += length_of_part(doctype.substr(offset)))
    {
        const std::string_view rest = doctype.substr(offset);
        // XML 1.0, conditionalSect: https://www.w3.org/TR/xml/#NT-conditionalSect. Only an external subset may hold one.
        if(rest.starts_with("<!["))
            return text_fault{offset, "a conditional section ('<![') is not allowed in the DOCTYPE of a document; remove it"};
        // XML 1.0, AttlistDecl: https://www.w3.org/TR/xml/#NT-AttlistDecl
        if(rest.starts_with("<!ATTLIST"))
            return text_fault{offset, "an attribute-list declaration ('<!ATTLIST') is not supported; write each attribute at its element"};
        if(is_parameter_entity_reference(rest))
            return text_fault{offset, "a reference to a parameter entity is not expanded, so its declarations would be lost; write them out in its place"};
    }
    return std::nullopt;
}

}

#endif
