#ifndef HPP_GUARD_NUCLEUS_XML_OPAQUE_PART_H
#define HPP_GUARD_NUCLEUS_XML_OPAQUE_PART_H

#include "xml_grammar.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace nucleus::xml {

struct delimiter_pair
{
    std::string_view start;
    std::string_view end;
};

// What stands in a comment, a processing instruction or a literal is no markup of the DOCTYPE.
inline constexpr std::array<delimiter_pair, 4> opaque_parts{{{"<!--", "-->"}, {"<?", "?>"}, {"\"", "\""}, {"'", "'"}}};

// XML 1.0, NameStartChar: https://www.w3.org/TR/xml/#NT-NameStartChar. Like the parser, this takes every character above
// U+007F for a part of a name.
inline bool starts_name(char c)
{
    const auto byte = static_cast<std::uint8_t>(c);
    return byte > 0x7F || in_ranges(xml_name_start_ranges, byte);
}

inline bool is_one_of(char c, std::string_view characters)
{
    return characters.find(c) != std::string_view::npos;
}

inline bool is_quotation_mark(char c)
{
    return c == '"' || c == '\'';
}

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

}

#endif
