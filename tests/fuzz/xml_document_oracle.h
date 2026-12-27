#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_XML_DOCUMENT_ORACLE_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_XML_DOCUMENT_ORACLE_H

#include "fuzz/xml_case.h"
#include "fuzz/xml_scan.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/keyspace/entry.h"

#include "nucleus/xml/xml_source.h"
#include "nucleus/xml/xml_emitter.h"

#include "nucleus/utility/escaped_text.h"

#include "nucleus/config_source/config_source.h"

#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <algorithm>
#include <string_view>

namespace nucleus::fuzz {

// Whether every byte is one ASCII character. A NUL among the first two bytes marks a wider encoding:
// https://www.w3.org/TR/xml/#sec-guessing
inline bool is_ascii(std::string_view text)
{
    return !text.empty() && text.substr(0, 2).find('\0') == std::string_view::npos &&
            std::ranges::all_of(text, [](char c)
                                { return static_cast<std::uint8_t>(c) < 0x80; });
}

inline std::string utf16_form(std::string_view ascii)
{
    std::string text = "\xFF\xFE";
    for(const char c : ascii)
    {
        text.push_back(c);
        text.push_back('\0');
    }
    return text;
}

// A load puts the label of the source before the reason, so a reason that is missing leaves the colon at the end.
inline std::optional<std::string> refusal_violation(std::string_view message)
{
    if(message.empty() || message.ends_with(": "))
        return "a refusal carries no reason";
    return std::nullopt;
}

inline std::optional<std::string> well_formedness_violation(std::string_view accepted)
{
    if(std::ranges::any_of(accepted, [](char c)
                           { return static_cast<std::uint8_t>(c) < 0x20 && xml_space.find(c) == std::string_view::npos; }))
        return "a document with a control character was accepted";
    const std::optional<xml_scan> seen = xml_scanner(accepted).scan();
    if(!seen)
        return std::nullopt;
    if(seen->broken)
        return "a document whose markup is broken was accepted";
    if(seen->roots != 1)
        return "a document with " + std::to_string(seen->roots) + " root elements was accepted";
    if(seen->outside != 0)
        return "a document with character data outside its root was accepted";
    if(seen->bad_references != 0)
        return "a document with a '&' that starts no reference was accepted";
    return std::nullopt;
}

// Without a schema each attribute and each bare element gives one entry, but for a bare root that only names the space.
inline std::optional<std::string> conservation_violation(std::string_view document, const std::vector<keyspace_entry> &entries, bool named)
{
    std::set<std::string> paths;
    for(const keyspace_entry &entry : entries)
        if(!paths.insert(entry.path).second)
            return "'" + escaped_text(entry.path) + "' was read twice";
    const std::optional<xml_scan> seen = xml_scanner(document).scan();
    if(!seen)
        return std::nullopt;
    const std::size_t given = seen->values - (named && seen->bare_root ? 1 : 0);
    if(paths.size() != given)
        return "the document gives " + std::to_string(given) + " values and the reader " + std::to_string(paths.size());
    return std::nullopt;
}

inline std::optional<std::string> pull_violation(std::string_view document, const xml_case &at)
{
    xml_source                 source = source_of(document, at);
    const config_source_result pulled = source.pull();
    if(!pulled)
        return refusal_violation(pulled.error().message);
    if(!is_ascii(document))
        return std::nullopt;
    if(std::optional<std::string> malformed = well_formedness_violation(document))
        return malformed;
    return conservation_violation(document, pulled->entries, at.named);
}

inline std::optional<std::string> encoding_violation(std::string_view document, const xml_case &at, const std::string &first)
{
    const std::string wide = outcome(loaded(utf16_form(document), at));
    if(wide != first)
        return "the UTF-16 form gives another outcome: " + first + " | " + wide;
    return std::nullopt;
}

inline std::optional<std::string> reload_violation(const config &first, const xml_case &at)
{
    const std::string_view             name    = at.named ? "site" : "";
    const expected<std::string, error> emitted = at.open ? xml::render_document_schema_blind(first, name) : xml::render_document(first, space_of(at), name);
    if(!emitted)
        return refusal_violation(emitted.error().message);
    // Without a space name an empty configuration is emitted as `<config />`, which reads as a value of its own.
    if(first.empty() && !at.named)
        return std::nullopt;
    const std::string before = shown_values(first), after = outcome(loaded(*emitted, at));
    if(before != after)
        return "the emitted document gives another outcome: " + before + " | " + escaped_text(*emitted) + " | " + after;
    return std::nullopt;
}

inline std::optional<std::string> xml_document_violation(std::string_view document, std::uint8_t options)
{
    const xml_case at = case_of(options);
    if(std::optional<std::string> violation = pull_violation(document, at))
        return violation;
    const load_result first = loaded(document, at);
    if(is_ascii(document))
        if(std::optional<std::string> violation = encoding_violation(document, at, outcome(first)))
            return violation;
    if(!first)
        return refusal_violation(first.error().message);
    if(is_ascii(document))
        if(std::optional<std::string> violation = well_formedness_violation(document))
            return violation;
    return reload_violation(*first, at);
}

}

#endif
