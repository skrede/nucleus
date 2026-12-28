#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_SCANNED_DOCUMENT_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_SCANNED_DOCUMENT_H

#include "nucleus/utility/escaped_text.h"

#include <set>
#include <string>
#include <vector>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <algorithm>
#include <string_view>

namespace nucleus::fuzz {

inline constexpr std::size_t path_cap = 4096;

namespace fault {

inline constexpr std::string_view markup                = "broken markup";
inline constexpr std::string_view no_root               = "no root element";
inline constexpr std::string_view second_root           = "a second root element";
inline constexpr std::string_view text_outside          = "character data outside its root";
inline constexpr std::string_view mixed_content         = "character data beside attributes or child elements";
inline constexpr std::string_view reference             = "a '&' that starts no reference";
inline constexpr std::string_view attribute_list        = "an attribute-list declaration in its DOCTYPE";
inline constexpr std::string_view parameter_reference   = "a parameter-entity reference in its DOCTYPE";
inline constexpr std::string_view conditional_section   = "a conditional section in its DOCTYPE";
inline constexpr std::string_view misplaced_declaration = "an XML declaration behind its start";
inline constexpr std::string_view comment               = "'--' in a comment";
inline constexpr std::string_view instruction           = "no white space behind the name of an instruction";
inline constexpr std::string_view declaration           = "a '<' or '>' in its XML declaration";
inline constexpr std::string_view unknown_declaration   = "an unknown declaration in its DOCTYPE";
inline constexpr std::string_view open_declaration      = "a '<' inside a declaration of its DOCTYPE";
inline constexpr std::string_view text_in_doctype       = "text between the declarations of its DOCTYPE";
inline constexpr std::string_view literal               = "a stray quotation mark in its DOCTYPE";
inline constexpr std::string_view attribute_value       = "a '<' in the value of an attribute";
inline constexpr std::string_view long_path             = "a key path longer than the cap";

}

struct scanned_value
{
    std::string path;
    std::string text;

    friend std::strong_ordering operator<=>(const scanned_value &, const scanned_value &) = default;
};

struct xml_scan
{
    // Each attribute but an `inherit` on the root, and each bare element but a root without a path.
    std::vector<scanned_value> values;
    std::set<std::string_view> faults;
};

// How paths are formed: whether the root only names the space, and the container with the key `name`, if any.
struct path_rule
{
    bool             named;
    std::string_view keyed;
};

inline bool is_long_path(std::string_view path)
{
    const auto characters = std::ranges::count_if(path, [](char c)
                                                  { return (static_cast<std::uint8_t>(c) & 0xC0U) != 0x80U; });
    return static_cast<std::size_t>(characters) > path_cap;
}

// The key can stand behind the fields it names, so their paths are completed once the instance has ended. Its attribute
// `extend` is grammar.
inline void insert_key(std::vector<scanned_value> &values, std::size_t first_value, const std::string &instance)
{
    const auto        first = values.begin() + static_cast<std::ptrdiff_t>(first_value);
    const std::string field = instance + "/name", grammar = instance + "/extend";
    const auto        key = std::ranges::find(first, values.end(), field, &scanned_value::path);
    if(key == values.end())
        return;
    const std::string segment = "/" + key->text;
    values.erase(std::remove_if(first, values.end(), [&grammar](const scanned_value &value)
                                { return value.path == grammar; }),
                 values.end());
    std::for_each(first, values.end(), [&instance, &segment](scanned_value &value)
                  { value.path.insert(instance.size(), segment); });
}

inline std::string shown(const std::vector<scanned_value> &values)
{
    std::string text;
    for(const scanned_value &value : values)
        text += " " + escaped_text(value.path) + "='" + escaped_text(value.text) + "'";
    return text;
}

inline std::optional<std::string> difference(std::vector<scanned_value> given, std::vector<scanned_value> read)
{
    std::ranges::sort(given);
    std::ranges::sort(read);
    if(given == read)
        return std::nullopt;
    return "the document gives" + shown(given) + " and the reader" + shown(read);
}

}

#endif
