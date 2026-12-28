#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_XML_DOCUMENT_ORACLE_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_XML_DOCUMENT_ORACLE_H

#include "fuzz/xml_case.h"
#include "fuzz/xml_scan.h"
#include "fuzz/narrow_text.h"
#include "fuzz/reference_scan.h"
#include "fuzz/declared_oracle.h"
#include "fuzz/scanned_document.h"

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
#include <cstdint>
#include <optional>
#include <algorithm>
#include <string_view>

namespace nucleus::fuzz {

// A load puts the label of the source before the reason, so a reason that is missing leaves the colon at the end.
inline std::optional<std::string> refusal_violation(std::string_view message)
{
    if(message.empty() || message.ends_with(": "))
        return "a refusal carries no reason";
    return std::nullopt;
}

inline std::optional<std::string> well_formedness_violation(const std::string &accepted, const xml_scan &seen)
{
    if(!each_character(accepted, is_character))
        return "a document with a character that XML does not allow was accepted";
    if(!seen.faults.empty())
        return "a document with " + std::string(*seen.faults.begin()) + " was accepted";
    return std::nullopt;
}

// Without a schema each attribute and each bare element gives one entry.
inline std::optional<std::string> conservation_violation(const xml_scan &seen, const std::vector<keyspace_entry> &entries)
{
    std::set<std::string>      paths;
    std::vector<scanned_value> read;
    for(const keyspace_entry &entry : entries)
    {
        if(!paths.insert(entry.path).second)
            return "'" + escaped_text(entry.path) + "' was read twice";
        read.push_back({entry.path, std::string(entry.value.text())});
    }
    return difference(seen.values, read);
}

inline std::optional<std::string> pull_violation(std::string_view document, const std::optional<std::string> &text, const xml_case &at)
{
    xml_source                 source = source_of(document, at);
    const config_source_result pulled = source.pull();
    if(!pulled)
        return refusal_violation(pulled.error().message);
    if(!text)
        return "a document whose bytes cannot be read was accepted";
    const xml_scan seen = xml_scanner(*text, {at.named, {}}).scan();
    if(std::optional<std::string> malformed = well_formedness_violation(*text, seen))
        return malformed;
    return conservation_violation(seen, pulled->entries);
}

// The mark of UTF-16 alone is no document, and with a NUL behind it, it is the mark of UTF-32.
inline std::optional<std::string> encoding_violation(const std::string &text, const xml_case &at, const std::string &first)
{
    if(text.empty() || text.front() == '\0')
        return std::nullopt;
    const std::string wide = outcome(loaded(utf16_form(text), at));
    if(wide != first)
        return "the UTF-16 form gives another outcome: " + first + " | " + wide;
    return std::nullopt;
}

// A known gap in the emitter: a selected instance may take its key from the selection alone. No value of the configuration
// holds the key then, so the emitted document names no instance to select.
inline bool lacks_selected_key(const config &first, const load_result &again, const xml_case &at)
{
    if(!at.selects || at.open || again || again.error().code != errc::invalid_selection)
        return false;
    const std::string beneath = std::string(keyed_container(at)) + "/";
    return !first.get(beneath + "name") && std::ranges::any_of(first.keys(), [&beneath](const std::string &key)
                                                               { return key.starts_with(beneath); });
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
    const load_result again  = loaded(*emitted, at);
    const std::string before = shown_values(first), after = outcome(again);
    if(before != after && !lacks_selected_key(first, again, at))
        return "the emitted document gives another outcome: " + before + " | " + escaped_text(*emitted) + " | " + after;
    return std::nullopt;
}

inline std::optional<std::string> text_violation(std::string_view document, const xml_case &at, const load_result &first)
{
    const std::optional<std::string> text = narrow_text(document);
    if(std::optional<std::string> violation = pull_violation(document, text, at))
        return violation;
    if(!text)
        return first ? std::optional<std::string>("a document whose bytes cannot be read was loaded") : std::nullopt;
    if(std::optional<std::string> violation = encoding_violation(*text, at, outcome(first)))
        return violation;
    if(!first || at.open)
        return std::nullopt;
    const xml_scan seen = xml_scanner(*text, {at.named, keyed_container(at)}).scan();
    if(std::optional<std::string> malformed = well_formedness_violation(*text, seen))
        return malformed;
    return schema_violation(document, seen, at);
}

// A document in a wide encoding is not judged against its text, since every other one is loaded in its UTF-16 form too.
inline std::optional<std::string> xml_document_violation(std::string_view document, std::uint8_t options)
{
    const xml_case    at    = case_of(options);
    const load_result first = loaded(document, at);
    if(!is_wide(document))
        if(std::optional<std::string> violation = text_violation(document, at, first))
            return violation;
    return first ? reload_violation(*first, at) : refusal_violation(first.error().message);
}

}

#endif
