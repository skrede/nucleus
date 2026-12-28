#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_XML_SCAN_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_XML_SCAN_H

#include "fuzz/value_text.h"
#include "fuzz/doctype_scan.h"
#include "fuzz/markup_cursor.h"
#include "fuzz/reference_scan.h"
#include "fuzz/scanned_document.h"

#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>
#include <string_view>

namespace nucleus::fuzz {

// Written from the grammar and without the reader's own helpers or its parser, so the two can disagree.
class xml_scanner
{
    struct open_element
    {
        std::string_view name;
        std::string      path;
        value_text       text;
        std::size_t      first_value;
        bool             bare;
    };

public:
    xml_scanner(std::string_view text, const path_rule &rule)
            : m_seen()
            , m_rule(rule)
            , m_rest(text)
            , m_open()
            , m_has_root(false)
    {
    }

    xml_scan scan()
    {
        m_rest.skip_space();
        if(m_rest.at("<?xml") && m_rest.at_declaration())
            note(m_rest.take_between("<?", "?>").find_first_of("<>") != std::string_view::npos, fault::declaration);
        while(!m_rest.at_end() && !m_rest.broken())
            read_markup_or_text();
        note(m_rest.broken() || !m_open.empty(), fault::markup);
        note(!m_has_root, fault::no_root);
        note(std::ranges::any_of(m_seen.values, is_long_path, &scanned_value::path), fault::long_path);
        return m_seen;
    }

private:
    xml_scan                  m_seen;
    path_rule                 m_rule;
    markup_cursor             m_rest;
    std::vector<open_element> m_open;
    bool                      m_has_root;

    void note(bool found, std::string_view what)
    {
        if(found)
            m_seen.faults.insert(what);
    }

    void read_markup_or_text()
    {
        if(m_rest.at("<!--"))
            scan_comment(m_rest, m_seen.faults);
        else if(m_rest.at("<?"))
            scan_instruction(m_rest, m_seen.faults);
        else if(m_rest.at("<![CDATA["))
            read_cdata();
        else if(m_rest.at("<!DOCTYPE") && m_open.empty())
            scan_doctype(m_rest, m_seen.faults);
        else if(m_rest.at("</"))
            read_end_tag();
        else if(m_rest.at("<"))
            read_start_tag();
        else
            read_text();
    }

    void read_cdata()
    {
        const std::string_view text = m_rest.take_between("<![CDATA[", "]]>");
        note(m_open.empty(), fault::text_outside);
        if(!m_open.empty())
            m_open.back().text.add_cdata(text);
    }

    void read_text()
    {
        const std::string_view text = m_rest.take_until("<");
        note(count_bad_references(text) != 0, fault::reference);
        note(m_open.empty() && text.find_first_not_of(xml_space) != std::string_view::npos, fault::text_outside);
        if(!m_open.empty())
            m_open.back().text.add_characters(text);
    }

    void read_start_tag()
    {
        m_rest.take("<");
        const bool             root = m_open.empty();
        const std::string_view name = m_rest.take_until(" \t\r\n/>");
        note(root && m_has_root, fault::second_root);
        m_has_root = true;
        if(!root)
            m_open.back().bare = false;
        m_open.push_back({name, root && m_rule.named ? std::string() : beneath(name), {}, m_seen.values.size(), true});
        note(is_long_path(m_open.back().path), fault::long_path);
        read_attributes(root);
        const bool closed = m_rest.at("/");
        m_rest.take(closed ? "/>" : ">");
        if(closed)
            close_element();
    }

    std::string beneath(std::string_view name) const
    {
        const std::string above = m_open.empty() ? std::string() : m_open.back().path;
        return above.empty() ? std::string(name) : above + "/" + std::string(name);
    }

    void read_attributes(bool root)
    {
        for(m_rest.skip_space(); !m_rest.broken() && !m_rest.at("/") && !m_rest.at(">"); m_rest.skip_space())
        {
            const std::string_view name = m_rest.take_until(" \t\r\n=/>");
            m_rest.skip_space();
            m_rest.take("=");
            m_rest.skip_space();
            const std::string_view raw = m_rest.take_quoted();
            note(count_bad_references(raw) != 0, fault::reference);
            note(raw.find('<') != std::string_view::npos, fault::attribute_value);
            if(!root || name != "inherit")
                m_seen.values.push_back({beneath(name), attribute_text(raw)});
            m_open.back().bare = false;
        }
    }

    void read_end_tag()
    {
        const std::string_view body = m_rest.take_between("</", ">");
        if(m_open.empty() || m_open.back().name != body.substr(0, body.find_last_not_of(xml_space) + 1))
            m_rest.break_off();
        else
            close_element();
    }

    void close_element()
    {
        const open_element closed = m_open.back();
        m_open.pop_back();
        if(closed.bare && !closed.path.empty())
            m_seen.values.push_back({closed.path, closed.text.text()});
        else
            note(closed.text.begun(), fault::mixed_content);
        if(!m_rule.keyed.empty() && closed.path == m_rule.keyed)
            insert_key(m_seen.values, closed.first_value, closed.path);
    }
};

}

#endif
