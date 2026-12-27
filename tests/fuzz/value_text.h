#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_VALUE_TEXT_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_VALUE_TEXT_H

#include "fuzz/reference_scan.h"

#include <string>
#include <cstddef>
#include <algorithm>
#include <string_view>

namespace nucleus::fuzz {

inline constexpr std::string_view xml_space = " \t\r\n";

// https://www.w3.org/TR/xml/#sec-line-ends
inline std::string with_line_feeds(std::string_view raw)
{
    std::string text;
    for(std::size_t i = 0; i < raw.size(); ++i)
        if(raw[i] != '\r')
            text.push_back(raw[i]);
        else if(raw.substr(i + 1, 1) != "\n")
            text.push_back('\n');
    return text;
}

// https://www.w3.org/TR/xml/#AVNormalize, for an attribute without a declared type.
inline std::string attribute_text(std::string_view raw)
{
    std::string text = with_line_feeds(raw);
    std::ranges::replace_if(text, [](char c)
                            { return c == '\n' || c == '\t'; }, ' ');
    return without_references(text);
}

// The text of one element. White space alone counts only between two pieces of the value.
class value_text
{
public:
    value_text()
            : m_text()
            , m_waiting()
            , m_begun(false)
    {
    }

    void add_characters(std::string_view raw)
    {
        if(raw.find_first_not_of(xml_space) != std::string_view::npos)
            add_piece(without_references(with_line_feeds(raw)));
        else if(m_begun)
            m_waiting += with_line_feeds(raw);
    }

    void add_cdata(std::string_view raw) { add_piece(with_line_feeds(raw)); }

    bool begun() const { return m_begun; }

    const std::string &text() const { return m_text; }

private:
    std::string m_text;
    std::string m_waiting;
    bool        m_begun;

    void add_piece(std::string_view piece)
    {
        m_text += m_waiting;
        m_text += piece;
        m_waiting.clear();
        m_begun = true;
    }
};

}

#endif
