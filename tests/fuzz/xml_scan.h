#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_XML_SCAN_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_XML_SCAN_H

#include "fuzz/reference_scan.h"

#include <vector>
#include <cstddef>
#include <optional>
#include <algorithm>
#include <string_view>

namespace nucleus::fuzz {

inline constexpr std::string_view xml_space = " \t\r\n";

struct xml_scan
{
    xml_scan()
            : values(0)
            , roots(0)
            , outside(0)
            , bad_references(0)
            , bare_root(false)
            , broken(false)
    {
    }

    // The attributes and the bare elements, but for an `inherit` on the root.
    std::size_t values;
    std::size_t roots;
    std::size_t outside;
    std::size_t bad_references;
    bool        bare_root;
    bool        broken;
};

// Written from the grammar and without the reader's own helpers or its parser, so the two can disagree.
class xml_scanner
{
    struct open_element
    {
        std::string_view name;
        bool             bare;
    };

public:
    explicit xml_scanner(std::string_view text)
            : m_seen()
            , m_rest(text)
            , m_open()
    {
    }

    std::optional<xml_scan> scan()
    {
        while(!m_rest.empty() && !m_seen.broken)
        {
            if(m_rest.starts_with("<!") && !m_rest.starts_with("<!--") && !m_rest.starts_with("<![CDATA["))
                return std::nullopt;
            read_markup_or_text();
        }
        m_seen.broken = m_seen.broken || !m_open.empty();
        return m_seen;
    }

private:
    xml_scan                  m_seen;
    std::string_view          m_rest;
    std::vector<open_element> m_open;

    void read_markup_or_text()
    {
        if(m_rest.starts_with("<!--"))
            take_between("<!--", "-->");
        else if(m_rest.starts_with("<?"))
            take_between("<?", "?>");
        else if(m_rest.starts_with("<![CDATA["))
            read_cdata();
        else if(m_rest.starts_with("</"))
            read_end_tag();
        else if(m_rest.starts_with('<'))
            read_start_tag();
        else
            read_text();
    }

    void read_cdata()
    {
        take_between("<![CDATA[", "]]>");
        if(m_open.empty())
            ++m_seen.outside;
    }

    void read_text()
    {
        const std::string_view text = take_until("<");
        m_seen.bad_references += count_bad_references(text);
        if(m_open.empty() && text.find_first_not_of(xml_space) != std::string_view::npos)
            ++m_seen.outside;
    }

    void read_start_tag()
    {
        take("<");
        const bool root = m_open.empty();
        if(!root)
            m_open.back().bare = false;
        const std::string_view name   = take_until(" \t\r\n/>");
        const bool             bare   = read_attributes(root) == 0;
        const bool             closed = m_rest.starts_with('/');
        take(closed ? "/>" : ">");
        m_seen.roots += root ? 1 : 0;
        m_open.push_back({name, bare});
        if(closed)
            close_element();
    }

    void read_end_tag()
    {
        const std::string_view body = take_between("</", ">");
        const std::string_view name = body.substr(0, body.find_first_of(xml_space));
        m_seen.broken               = m_seen.broken || m_open.empty() || m_open.back().name != name;
        if(!m_seen.broken)
            close_element();
    }

    void close_element()
    {
        const bool bare = m_open.back().bare;
        m_open.pop_back();
        m_seen.values += bare ? 1 : 0;
        if(m_open.empty())
            m_seen.bare_root = bare;
    }

    std::size_t read_attributes(bool root)
    {
        std::size_t count = 0;
        for(skip_space(); !m_seen.broken && !m_rest.starts_with('/') && !m_rest.starts_with('>'); skip_space())
        {
            const std::string_view name = take_until(" \t\r\n=/>");
            skip_space();
            take("=");
            skip_space();
            const std::string_view quote = m_rest.starts_with('\'') ? "'" : "\"";
            m_seen.bad_references += count_bad_references(take_between(quote, quote));
            if(!root || name != "inherit")
                ++m_seen.values;
            ++count;
        }
        return count;
    }

    void skip_space() { m_rest.remove_prefix(std::min(m_rest.find_first_not_of(xml_space), m_rest.size())); }

    void take(std::string_view expected)
    {
        if(m_rest.starts_with(expected))
            m_rest.remove_prefix(expected.size());
        else
            m_seen.broken = true;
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
};

}

#endif
