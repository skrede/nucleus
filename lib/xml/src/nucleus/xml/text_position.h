#ifndef HPP_GUARD_NUCLEUS_XML_TEXT_POSITION_H
#define HPP_GUARD_NUCLEUS_XML_TEXT_POSITION_H

#include "nucleus/format.h"

#include <string>
#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <string_view>

namespace nucleus::xml {

struct text_position
{
    std::size_t line;
    std::size_t column;
};

inline constexpr std::string_view utf8_byte_order_mark = "\xEF\xBB\xBF";

inline bool continues_character(char byte)
{
    return (static_cast<std::uint8_t>(byte) & 0xC0U) == 0x80U;
}

// A line ends as in XML 1.0 section 2.11, https://www.w3.org/TR/xml/#sec-line-ends. Characters are counted instead of bytes,
// so a position is the same in every encoding of a document.
inline text_position position_at(std::string_view text, std::size_t offset)
{
    const std::size_t start = text.starts_with(utf8_byte_order_mark) ? utf8_byte_order_mark.size() : 0;
    const std::size_t end   = std::min(offset, text.size());
    text_position     position{1, 1};
    for(std::size_t i = start; i < end; ++i)
    {
        const bool lone_return = text[i] == '\r' && text.substr(i + 1, 1) != "\n";
        if(text[i] == '\n' || lone_return)
            position = text_position{position.line + 1, 1};
        else if(!continues_character(text[i]))
            ++position.column;
    }
    return position;
}

inline std::string shown_position(const text_position &position)
{
    return nucleus::format("line {}, column {}", position.line, position.column);
}

}

#endif
