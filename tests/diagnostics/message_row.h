#ifndef HPP_GUARD_NUCLEUS_TESTS_DIAGNOSTICS_MESSAGE_ROW_H
#define HPP_GUARD_NUCLEUS_TESTS_DIAGNOSTICS_MESSAGE_ROW_H

#include "known_failing/diagnostics/forged_message.h"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>

namespace nucleus::message_test {

// The texts that reach the message. An earlier rule can refuse line breaks, what XML does not allow in a text or a name, every
// control, or all but the letters of a name. On Windows a path that was normalized has a slash for each backslash.
enum class reaching
{
    any_text,
    one_line_text,
    path_text,
    xml_text,
    xml_name,
    printable_text,
    utf8_letters
};

struct message_row
{
    std::string label;
    // The message that the text provokes; empty when nothing was refused.
    std::string (*provoked_with)(const std::string &text);
    std::size_t reasons;
    reaching    texts;
};

inline std::string forging_without(char refused)
{
    std::string text = known_failing::forging_text;
    std::erase(text, refused);
    return text;
}

// XML 1.0 Fifth Edition allows U+061C, a bidirectional control, in a name: https://www.w3.org/TR/xml/#NT-NameStartChar
inline const std::string forging_name = "x\xd8\x9c";

inline std::vector<std::string> texts_for(reaching texts)
{
    switch(texts)
    {
        case reaching::any_text:       return {known_failing::forging_text, known_failing::printable_text};
        case reaching::one_line_text:  return {forging_without('\n'), known_failing::printable_text};
        case reaching::path_text:      return {known_failing::forging_text, "caf\xc3\xa9"};
        case reaching::xml_text:       return {forging_without('\033'), known_failing::printable_text};
        case reaching::xml_name:       return {forging_name, "caf\xc3\xa9"};
        case reaching::printable_text: return {known_failing::printable_text};
        case reaching::utf8_letters:   return {"caf\xc3\xa9"};
    }
    return {};
}

inline std::string faults_of(const message_row &row)
{
    std::string found;
    for(const std::string &text : texts_for(row.texts))
        found += known_failing::misquoted_parts(row.provoked_with(text), row.reasons, text);
    return found;
}

inline void check_rows(const std::vector<message_row> &rows)
{
    for(const message_row &row : rows)
    {
        CAPTURE(row.label);
        CHECK(faults_of(row) == "");
    }
}

}

#endif
