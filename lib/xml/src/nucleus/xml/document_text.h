#ifndef HPP_GUARD_NUCLEUS_XML_DOCUMENT_TEXT_H
#define HPP_GUARD_NUCLEUS_XML_DOCUMENT_TEXT_H

#include "xml_grammar.h"

#include "nucleus/format.h"

#include <string>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace nucleus::xml {

struct text_fault
{
    std::size_t offset;
    std::string reason;
};

struct unit_layout
{
    std::size_t width;
    bool        big_endian;
};

inline void append_utf8_sequence(std::string &out, std::uint32_t character, std::uint32_t lead, std::uint32_t tail_count)
{
    std::uint32_t shift = 6 * tail_count;
    out.push_back(static_cast<char>(lead | (character >> shift)));
    while(shift > 0)
    {
        shift -= 6;
        out.push_back(static_cast<char>(0x80U | ((character >> shift) & 0x3FU)));
    }
}

// What is no character becomes a byte that no UTF-8 text holds, so character_fault finds it in its place.
inline void append_utf8(std::string &out, std::uint32_t character)
{
    if(character > 0x10FFFF || (character >= 0xD800 && character <= 0xDFFF))
        out.push_back('\xFF');
    else if(character < 0x80)
        out.push_back(static_cast<char>(character));
    else if(character < 0x800)
        append_utf8_sequence(out, character, 0xC0, 1);
    else if(character < 0x10000)
        append_utf8_sequence(out, character, 0xE0, 2);
    else
        append_utf8_sequence(out, character, 0xF0, 3);
}

// A unit that the bytes do not complete is no character.
inline std::uint32_t unit_at(std::string_view bytes, std::size_t offset, const unit_layout &layout)
{
    if(offset + layout.width > bytes.size())
        return 0xFFFFFFFF;
    std::uint32_t unit = 0;
    for(std::size_t i = 0; i < layout.width; ++i)
        unit = (unit << 8) | static_cast<std::uint8_t>(bytes[offset + (layout.big_endian ? i : layout.width - 1 - i)]);
    return unit;
}

// Unicode 15.0, table 3-5 "UTF-16 Bit Distribution".
inline std::optional<std::uint32_t> surrogate_pair(std::uint32_t high, std::uint32_t low)
{
    if(high < 0xD800 || high > 0xDBFF || low < 0xDC00 || low > 0xDFFF)
        return std::nullopt;
    return 0x10000 + ((high & 0x3FFU) << 10) + (low & 0x3FFU);
}

inline std::string converted_to_utf8(std::string_view bytes, const unit_layout &layout)
{
    std::string text;
    text.reserve(bytes.size());
    for(std::size_t offset = 0; offset < bytes.size(); offset += layout.width)
    {
        std::uint32_t character = unit_at(bytes, offset, layout);
        if(layout.width == 2)
            if(const auto pair = surrogate_pair(character, unit_at(bytes, offset + 2, layout)))
            {
                character = *pair;
                offset += 2;
            }
        append_utf8(text, character);
    }
    return text;
}

inline std::optional<text_fault> character_fault(std::string_view text)
{
    for(std::size_t offset = 0; offset < text.size();)
    {
        const auto decoded = decode_utf8(text, offset);
        if(!decoded)
            return text_fault{offset, "the text is not valid in its encoding"};
        if(!in_ranges(xml_char_ranges, decoded->value))
            return text_fault{offset, nucleus::format("the character U+{:04X} is not allowed in XML", decoded->value)};
        offset += decoded->length;
    }
    return std::nullopt;
}

}

#endif
