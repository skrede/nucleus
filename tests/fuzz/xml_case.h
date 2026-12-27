#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_XML_CASE_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_XML_CASE_H

#include "fuzz/xml_spaces.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/utility/escaped_text.h"

#include "nucleus/config_source/source_stack.h"

#include <string>
#include <cstdint>
#include <optional>
#include <string_view>

namespace nucleus::fuzz {

struct xml_case
{
    bool open;
    bool named;
    bool selects;
};

// The digits '0' to '7' name the eight cases, so a corpus file can be read and written by hand.
inline xml_case case_of(std::uint8_t options)
{
    return xml_case{(options & 1U) != 0, (options & 2U) != 0, (options & 4U) != 0};
}

inline const config_space &space_of(const xml_case &at)
{
    static const config_space open = sealed({}), declared = cluster_space();
    return at.open ? open : declared;
}

inline xml_source source_of(std::string_view document, const xml_case &at)
{
    xml_source source = xml_source::from(xml_source_options::of_string(std::string(document)));
    if(at.named)
        source.with_space_name("site");
    return source;
}

// Without a schema there is no primary key, and a selection would refuse every document.
inline load_options options_of(const xml_case &at)
{
    load_options options;
    if(at.selects && !at.open)
        options.selection = "a";
    return options;
}

inline load_result loaded(std::string_view document, const xml_case &at)
{
    return load_config(space_of(at), source_stack{source_of(document, at)}, options_of(at));
}

inline std::string shown_values(const config &loaded)
{
    std::string text = "loaded:";
    for(const std::string &key : loaded.keys())
    {
        const std::optional<std::string> value = loaded.get(key);
        text += " " + escaped_text(key) + (value ? "='" + escaped_text(*value) + "'" : " without a value");
    }
    return text;
}

inline std::string outcome(const load_result &result)
{
    return result ? shown_values(*result) : "refused: " + to_string(result.error());
}

}

#endif
