#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_DOCTYPE_SCAN_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_DOCTYPE_SCAN_H

#include "fuzz/markup_cursor.h"
#include "fuzz/scanned_document.h"

#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <string_view>

namespace nucleus::fuzz {

// Reads a comment to its end: https://www.w3.org/TR/xml/#NT-Comment
inline void scan_comment(markup_cursor &rest, std::set<std::string_view> &faults)
{
    const std::string_view text = rest.take_between("<!--", "-->");
    if(text.find("--") != std::string_view::npos || text.ends_with('-'))
        faults.insert(fault::comment);
}

// https://www.w3.org/TR/xml/#NT-PI
inline void scan_instruction(markup_cursor &rest, std::set<std::string_view> &faults)
{
    const bool declaration = rest.at_declaration();
    if(declaration)
        faults.insert(fault::misplaced_declaration);
    markup_cursor          text(rest.take_between("<?", "?>"));
    const std::string_view name = text.take_name();
    if(!declaration && (name.empty() || !starts_name(name.front()) || (!text.at_end() && !text.at_space())))
        faults.insert(fault::instruction);
}

// The declaration in a DOCTYPE that is being read. Each literal in `fields` is written as one quotation mark.
struct doctype_part
{
    std::string_view keyword;
    std::string      fields;
};

// https://www.w3.org/TR/xml/#NT-ExternalID and https://www.w3.org/TR/xml/#NT-EntityDef
inline bool takes_literal(const doctype_part &part, std::string_view literal)
{
    if(part.fields.empty() || xml_space.find(part.fields.back()) == std::string_view::npos)
        return false;
    std::vector<std::string_view> fields;
    markup_cursor                 rest(part.fields);
    for(rest.skip_space(); !rest.at_end(); rest.skip_space())
        if(const std::string_view field = rest.at("\"") ? rest.take_one() : rest.take_until(" \t\r\n\""); field != "%")
            fields.push_back(field);
    if(fields.size() == 1)
        return part.keyword == "<!ENTITY" && fields[0] != "\"";
    if(part.keyword.empty() || part.keyword == "<!ELEMENT" || fields.size() < 2 || fields[0] == "\"")
        return false;
    if(fields[1] == "PUBLIC")
        return fields.size() == 2 ? literal.find('<') == std::string_view::npos : fields.size() == 3 && fields[2] == "\"";
    return fields[1] == "SYSTEM" && fields.size() == 2;
}

inline void note_doctype_faults(const markup_cursor &rest, std::set<std::string_view> &faults)
{
    if(rest.at("<!["))
        faults.insert(fault::conditional_section);
    if(rest.at("<!ATTLIST"))
        faults.insert(fault::attribute_list);
    if(rest.at_parameter_reference())
        faults.insert(fault::parameter_reference);
}

inline doctype_part take_declaration_start(markup_cursor &rest, std::set<std::string_view> &faults)
{
    const std::string_view keyword = rest.take_keyword({"<!ELEMENT", "<!ENTITY", "<!NOTATION"});
    if(!keyword.empty())
        return {keyword, {}};
    faults.insert(fault::unknown_declaration);
    return {"<!", {}};
}

// Behind a literal stands another one, the end of the declaration, or https://www.w3.org/TR/xml/#NT-NDataDecl
inline void take_doctype_character(markup_cursor &rest, doctype_part &part, std::set<std::string_view> &faults)
{
    if(rest.at(">") || rest.at("[") || rest.at("]"))
        part = {};
    else if(!rest.at_space())
    {
        const std::size_t last = part.fields.find_last_not_of(xml_space);
        if(part.keyword.empty())
            faults.insert(fault::text_in_doctype);
        else if(last != std::string::npos && part.fields[last] == '"' && !(part.keyword == "<!ENTITY" && rest.at("NDATA")))
            faults.insert(fault::literal);
    }
    part.fields += rest.take_one();
}

// A literal runs from any quotation mark to the next equal one, wherever it stands.
inline void take_doctype_literal(markup_cursor &rest, doctype_part &part, std::set<std::string_view> &faults)
{
    if(!takes_literal(part, rest.take_quoted()))
        faults.insert(fault::literal);
    part.fields += '"';
}

inline void take_doctype_part(markup_cursor &rest, doctype_part &part, std::set<std::string_view> &faults)
{
    if(rest.at("<") && !part.keyword.empty())
        faults.insert(fault::open_declaration);
    if(rest.at("<!--"))
        scan_comment(rest, faults);
    else if(rest.at("<?"))
        scan_instruction(rest, faults);
    else if(rest.at("<!"))
        part = take_declaration_start(rest, faults);
    else if(rest.at("\"") || rest.at("'"))
        take_doctype_literal(rest, part, faults);
    else if(rest.at_parameter_reference())
        rest.take_between("%", ";");
    else
        take_doctype_character(rest, part, faults);
}

// Takes a DOCTYPE to its '>': https://www.w3.org/TR/xml/#NT-doctypedecl
inline void scan_doctype(markup_cursor &rest, std::set<std::string_view> &faults)
{
    std::size_t  open = 1;
    doctype_part part{"<!DOCTYPE", {}};
    rest.take(part.keyword);
    while(open > 0 && !rest.broken())
    {
        note_doctype_faults(rest, faults);
        if(rest.at("<!") && !rest.at("<!--"))
            ++open;
        else if(rest.at(">"))
            --open;
        if(rest.at_end())
            rest.break_off();
        else
            take_doctype_part(rest, part, faults);
    }
}

}

#endif
