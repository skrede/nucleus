#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_MARKUP_CURSOR_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_MARKUP_CURSOR_H

#include "fuzz/value_text.h"

#include <string>
#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <string_view>

namespace nucleus::fuzz {

inline std::string lower_case(std::string_view text)
{
    std::string lower(text);
    for(char &c : lower)
        if(c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    return lower;
}

// https://www.w3.org/TR/xml/#NT-NameStartChar, with every character above U+007F, as the reader documents it.
inline bool starts_name(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == ':' || static_cast<std::uint8_t>(c) > 0x7F;
}

inline bool continues_name(char c)
{
    return starts_name(c) || (c >= '0' && c <= '9') || c == '-' || c == '.';
}

// Takes markup from the front of a text. What is not there breaks the text.
class markup_cursor
{
public:
    explicit markup_cursor(std::string_view text)
            : m_rest(text)
            , m_broken(false)
    {
    }

    bool broken() const { return m_broken; }

    bool at_end() const { return m_rest.empty(); }

    bool at(std::string_view start) const { return m_rest.starts_with(start); }

    // https://www.w3.org/TR/xml/#NT-PITarget reserves the name in any case.
    bool at_declaration() const
    {
        if(!at("<?"))
            return false;
        const std::string_view target = m_rest.substr(2);
        const auto             end    = std::ranges::find_if_not(target, continues_name);
        return lower_case(target.substr(0, static_cast<std::size_t>(end - target.begin()))) == "xml";
    }

    // https://www.w3.org/TR/xml/#NT-PEReference
    bool at_parameter_reference() const { return at("%") && m_rest.size() > 1 && starts_name(m_rest[1]); }

    void break_off() { m_broken = true; }

    void skip_space() { m_rest.remove_prefix(std::min(m_rest.find_first_not_of(xml_space), m_rest.size())); }

    void skip_character() { m_rest.remove_prefix(std::min<std::size_t>(1, m_rest.size())); }

    void take(std::string_view expected)
    {
        if(at(expected))
            m_rest.remove_prefix(expected.size());
        else
            break_off();
    }

    std::string_view take_until(std::string_view stops)
    {
        const std::string_view taken = m_rest.substr(0, m_rest.find_first_of(stops));
        m_rest.remove_prefix(taken.size());
        return taken;
    }

    std::string_view take_between(std::string_view start, std::string_view end)
    {
        take(start);
        const std::string_view taken = m_rest.substr(0, m_rest.find(end));
        m_rest.remove_prefix(taken.size());
        take(end);
        return taken;
    }

    std::string_view take_quoted()
    {
        const std::string_view quote = at("'") ? "'" : "\"";
        return take_between(quote, quote);
    }

private:
    std::string_view m_rest;
    bool             m_broken;
};

}

#endif
