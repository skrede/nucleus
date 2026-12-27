#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_REFERENCE_SCAN_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_REFERENCE_SCAN_H

#include <array>
#include <string>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <charconv>
#include <optional>
#include <string_view>
#include <system_error>

namespace nucleus::fuzz {

// https://www.w3.org/TR/xml/#NT-Char
inline bool is_character(std::uint32_t number)
{
    return number == 0x9 || number == 0xA || number == 0xD || (number >= 0x20 && number <= 0xD7FF) ||
            (number >= 0xE000 && number <= 0xFFFD) || (number >= 0x10000 && number <= 0x10FFFF);
}

inline std::optional<std::uint32_t> numbered_character(std::string_view digits, std::int32_t base)
{
    std::uint32_t                number = 0;
    const char *const            end    = digits.data() + digits.size();
    const std::from_chars_result read   = std::from_chars(digits.data(), end, number, base);
    if(read.ec != std::errc{} || read.ptr != end || !is_character(number))
        return std::nullopt;
    return number;
}

struct scanned_character
{
    std::uint32_t number;
    std::size_t   length;
};

// https://www.w3.org/TR/xml/#NT-Reference, with the predefined entities as the only names. `text` starts at the '&'.
inline std::optional<scanned_character> reference_at(std::string_view text)
{
    constexpr std::array<std::pair<std::string_view, std::uint32_t>, 5> predefined{{{"amp", 0x26}, {"lt", 0x3C}, {"gt", 0x3E}, {"quot", 0x22}, {"apos", 0x27}}};
    const std::size_t                                                   end = text.find(';');
    if(end == std::string_view::npos)
        return std::nullopt;
    const std::string_view body = text.substr(1, end - 1);
    for(const auto &[name, number] : predefined)
        if(body == name)
            return scanned_character{number, end + 1};
    if(!body.starts_with('#'))
        return std::nullopt;
    const bool hex    = body.starts_with("#x");
    const auto number = numbered_character(body.substr(hex ? 2 : 1), hex ? 16 : 10);
    return number ? std::optional(scanned_character{*number, end + 1}) : std::nullopt;
}

inline std::size_t count_bad_references(std::string_view text)
{
    std::size_t count = 0;
    for(std::size_t at = text.find('&'); at != std::string_view::npos; at = text.find('&', at + 1))
        if(!reference_at(text.substr(at)))
            ++count;
    return count;
}

// RFC 3629, section 3.
inline void append_character(std::string &text, std::uint32_t number)
{
    if(number < 0x80)
    {
        text.push_back(static_cast<char>(number));
        return;
    }
    const std::uint32_t tail = number < 0x800 ? 1 : (number < 0x10000 ? 2 : 3);
    text.push_back(static_cast<char>(((0xFF00U >> (tail + 1)) & 0xFFU) | (number >> (6 * tail))));
    for(std::uint32_t left = tail; left > 0; --left)
        text.push_back(static_cast<char>(0x80U | ((number >> (6 * (left - 1))) & 0x3FU)));
}

inline std::string without_references(std::string_view text)
{
    std::string decoded;
    while(!text.empty())
    {
        const auto reference = text.starts_with('&') ? reference_at(text) : std::nullopt;
        if(reference)
            append_character(decoded, reference->number);
        else
            decoded.push_back(text.front());
        text.remove_prefix(reference ? reference->length : 1);
    }
    return decoded;
}

}

#endif
