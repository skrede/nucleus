#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_REFERENCE_SCAN_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_REFERENCE_SCAN_H

#include <array>
#include <cstddef>
#include <cstdint>
#include <charconv>
#include <algorithm>
#include <string_view>
#include <system_error>

namespace nucleus::fuzz {

// https://www.w3.org/TR/xml/#NT-Char
inline bool names_character(std::string_view digits, std::int32_t base)
{
    std::uint32_t                number = 0;
    const char *const            end    = digits.data() + digits.size();
    const std::from_chars_result read   = std::from_chars(digits.data(), end, number, base);
    if(read.ec != std::errc{} || read.ptr != end)
        return false;
    return number == 0x9 || number == 0xA || number == 0xD || (number >= 0x20 && number <= 0xD7FF) ||
            (number >= 0xE000 && number <= 0xFFFD) || (number >= 0x10000 && number <= 0x10FFFF);
}

// https://www.w3.org/TR/xml/#NT-Reference, with the predefined entities as the only names. `text` starts at the '&'.
inline bool starts_reference(std::string_view text)
{
    constexpr std::array<std::string_view, 5> predefined{"amp", "lt", "gt", "quot", "apos"};
    const std::size_t                         end = text.find(';');
    if(end == std::string_view::npos)
        return false;
    const std::string_view body = text.substr(1, end - 1);
    if(body.starts_with("#x"))
        return names_character(body.substr(2), 16);
    if(body.starts_with('#'))
        return names_character(body.substr(1), 10);
    return std::ranges::find(predefined, body) != predefined.end();
}

inline std::size_t count_bad_references(std::string_view text)
{
    std::size_t count = 0;
    for(std::size_t at = text.find('&'); at != std::string_view::npos; at = text.find('&', at + 1))
        if(!starts_reference(text.substr(at)))
            ++count;
    return count;
}

}

#endif
