#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_NARROW_TEXT_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_NARROW_TEXT_H

#include "fuzz/markup_cursor.h"
#include "fuzz/reference_scan.h"

#include <bit>
#include <set>
#include <array>
#include <string>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <algorithm>
#include <string_view>

namespace nucleus::fuzz {

inline constexpr std::string_view narrow_mark = "\xEF\xBB\xBF";

inline bool is_ascii(std::string_view text)
{
    return std::ranges::all_of(text, [](char c)
                               { return static_cast<std::uint8_t>(c) < 0x80; });
}

// A NUL among the first two bytes marks a wider encoding, and so does a byte order mark: https://www.w3.org/TR/xml/#sec-guessing
inline bool is_wide(std::string_view document)
{
    return document.substr(0, 2).find('\0') != std::string_view::npos || document.starts_with("\xFF\xFE") || document.starts_with("\xFE\xFF");
}

// RFC 3629, section 3. `text` is not empty. A number that a shorter form could hold, a surrogate and one past U+10FFFF are invalid.
inline std::optional<scanned_character> character_at(std::string_view text)
{
    constexpr std::array<std::uint32_t, 5> smallest{0, 0, 0x80, 0x800, 0x10000};
    const auto                             lead   = static_cast<std::uint8_t>(text.front());
    const auto                             ones   = static_cast<std::size_t>(std::countl_one(lead));
    const std::size_t                      length = std::max<std::size_t>(ones, 1);
    if(ones == 1 || length > 4 || text.size() < length)
        return std::nullopt;
    std::uint32_t number = lead & (0xFFU >> (ones + 1));
    for(const char c : text.substr(1, length - 1))
    {
        const auto byte = static_cast<std::uint8_t>(c);
        if(std::countl_one(byte) != 1)
            return std::nullopt;
        number = number * 64 + (byte & 0x3FU);
    }
    if(number < smallest[length] || (number >= 0xD800 && number <= 0xDFFF) || number > 0x10FFFF)
        return std::nullopt;
    return scanned_character{number, length};
}

template<typename Predicate>
bool each_character(std::string_view text, Predicate holds)
{
    while(!text.empty())
    {
        const std::optional<scanned_character> character = character_at(text);
        if(!character || !holds(character->number))
            return false;
        text.remove_prefix(character->length);
    }
    return true;
}

inline std::string_view take_declared_value(markup_cursor &rest)
{
    rest.skip_space();
    const bool assigned = rest.at("=");
    if(assigned)
        rest.take("=");
    rest.skip_space();
    if(rest.at("\"") || rest.at("'"))
        return rest.take_quoted();
    return assigned ? rest.take_until(" \t\r\n=\"'") : std::string_view();
}

// The encoding in lower case that the text between '<?xml' and '?>' declares, or nullopt where it holds anything besides the
// three names, each once, or a value in which another could hide: https://www.w3.org/TR/xml/#NT-XMLDecl. Missing quotes or a missing '=' are read as documented.
inline std::optional<std::string> encoding_in(std::string_view declaration)
{
    std::set<std::string_view> left{"version", "encoding", "standalone"};
    std::string                encoding = "utf-8";
    markup_cursor              rest(declaration);
    for(rest.skip_space(); !rest.at_end(); rest.skip_space())
    {
        const std::string_view name = rest.take_until(" \t\r\n=\"'");
        if(left.erase(name) == 0)
            return std::nullopt;
        const std::string_view value = take_declared_value(rest);
        if(rest.broken())
            return std::nullopt;
        if(name == "encoding")
            encoding = lower_case(value);
        else if(value.find_first_of(" \t\r\n=\"'") != std::string_view::npos)
            return std::nullopt;
    }
    return encoding;
}

inline std::optional<std::string> declared_name(std::string_view text)
{
    markup_cursor rest(text);
    rest.skip_space();
    if(!rest.at("<?xml") || !rest.at_declaration())
        return "utf-8";
    const std::string_view declaration = rest.take_between("<?xml", "?>");
    return rest.broken() ? std::optional<std::string>("utf-8") : encoding_in(declaration);
}

// The UTF-8 text of a document of 8-bit text, or nullopt where the reader has to refuse its bytes.
inline std::optional<std::string> narrow_text(std::string_view document)
{
    const bool marked = document.starts_with(narrow_mark);
    if(marked)
        document.remove_prefix(narrow_mark.size());
    const std::optional<std::string> name   = declared_name(document);
    const bool                       latin1 = name == "iso-8859-1" || name == "latin1";
    if(latin1 && !marked)
    {
        std::string text;
        for(const char c : document)
            append_character(text, static_cast<std::uint8_t>(c));
        return text;
    }
    const bool known = latin1 || name == "utf-8" || name == "utf8";
    if(!known && !is_ascii(document))
        return std::nullopt;
    const bool valid = each_character(document, [](std::uint32_t)
                                      { return true; });
    return valid ? std::optional(std::string(document)) : std::nullopt;
}

// `text` is valid UTF-8.
inline std::string utf16_form(std::string_view text)
{
    std::string wide = "\xFF\xFE";
    const auto  add  = [&wide](std::uint32_t unit)
    {
        wide.push_back(static_cast<char>(unit & 0xFFU));
        wide.push_back(static_cast<char>(unit >> 8U));
    };
    each_character(text, [&add](std::uint32_t number)
                   {
                       if(number >= 0x10000)
                           add(0xD800U + ((number - 0x10000U) >> 10U));
                       add(number >= 0x10000 ? 0xDC00U + ((number - 0x10000U) & 0x3FFU) : number);
                       return true; });
    return wide;
}

}

#endif
