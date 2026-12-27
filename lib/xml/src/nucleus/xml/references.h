#ifndef HPP_GUARD_NUCLEUS_XML_REFERENCES_H
#define HPP_GUARD_NUCLEUS_XML_REFERENCES_H

#include "xml_grammar.h"
#include "document_text.h"

#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/utility/escaped_text.h"

#include <array>
#include <string>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <algorithm>
#include <string_view>

namespace nucleus::xml {

struct predefined_entity
{
    std::string_view name;
    char             character;
};

// XML 1.0 Fifth Edition, 4.6 Predefined Entities: https://www.w3.org/TR/xml/#sec-predefined-ent
inline constexpr std::array<predefined_entity, 5> predefined_entities{
        {{"amp", '&'}, {"lt", '<'}, {"gt", '>'}, {"quot", '"'}, {"apos", '\''}}};

inline std::optional<std::uint32_t> digit_of(char c, std::uint32_t base)
{
    if(c >= '0' && c <= '9')
        return static_cast<std::uint32_t>(c - '0');
    if(base == 16 && c >= 'a' && c <= 'f')
        return static_cast<std::uint32_t>(c - 'a' + 10);
    if(base == 16 && c >= 'A' && c <= 'F')
        return static_cast<std::uint32_t>(c - 'A' + 10);
    return std::nullopt;
}

// A number past the last character stays past it, so any count of digits is read without overflow.
inline std::optional<std::uint32_t> character_number(std::string_view digits, std::uint32_t base)
{
    if(digits.empty())
        return std::nullopt;
    std::uint32_t number = 0;
    for(const char c : digits)
    {
        const auto digit = digit_of(c, base);
        if(!digit)
            return std::nullopt;
        if(number <= 0x10FFFF)
            number = (number * base) + *digit;
    }
    return number;
}

// XML 1.0 Fifth Edition, CharRef: https://www.w3.org/TR/xml/#NT-CharRef. `body` is what stands between '&#' and ';'.
inline expected<std::uint32_t, std::string> numeric_reference(std::string_view body)
{
    const bool hex    = body.starts_with('x');
    const auto number = character_number(hex ? body.substr(1) : body, hex ? 16 : 10);
    if(!number)
        return unexpected(nucleus::format("'&#{};' is not a character reference", escaped_text(body)));
    if(!in_ranges(xml_char_ranges, *number))
        return unexpected(nucleus::format("'&#{};' refers to a character that XML does not allow", escaped_text(body)));
    return *number;
}

inline expected<std::uint32_t, std::string> referenced_character(std::string_view body)
{
    if(body.starts_with('#'))
        return numeric_reference(body.substr(1));
    for(const predefined_entity &entity : predefined_entities)
        if(entity.name == body)
            return static_cast<std::uint32_t>(entity.character);
    if(!is_valid_xml_name(body))
        return unexpected(std::string("a '&' starts no reference"));
    return unexpected(nucleus::format("the entity '&{};' is not one of the five that XML predefines, and entities that a document "
                                      "declares are not supported",
                                      escaped_text(body)));
}

// The offset of a fault is that of the '&' in `text`.
inline expected<std::string, text_fault> decoded_references(std::string_view text)
{
    std::string decoded;
    std::size_t from = 0;
    for(std::size_t start = text.find('&'); start != std::string_view::npos; start = text.find('&', from))
    {
        const std::size_t end       = text.find_first_of(";&", start + 1);
        const bool        ends      = end != std::string_view::npos && text[end] == ';';
        const auto        character = referenced_character(ends ? text.substr(start + 1, end - start - 1) : std::string_view{});
        if(!character)
            return unexpected(text_fault{start, character.error() + "; a literal '&' is written '&amp;'"});
        decoded.append(text.substr(from, start - from));
        append_utf8(decoded, *character);
        from = end + 1;
    }
    decoded.append(text.substr(from));
    return decoded;
}

// The parser shortens a line end in a value to one character, so the '&' at `offset` of the value is found in the source by
// its count.
inline std::size_t offset_in_source(std::string_view source, std::size_t value_offset, std::string_view value, std::size_t offset)
{
    const std::string_view before = value.substr(0, offset);
    std::size_t            at     = source.find('&', value_offset);
    for(auto count = std::count(before.begin(), before.end(), '&'); count > 0; --count)
        at = source.find('&', at + 1);
    return at;
}

}

#endif
