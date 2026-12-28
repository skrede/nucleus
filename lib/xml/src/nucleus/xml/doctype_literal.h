#ifndef HPP_GUARD_NUCLEUS_XML_DOCTYPE_LITERAL_H
#define HPP_GUARD_NUCLEUS_XML_DOCTYPE_LITERAL_H

#include "formatting.h"
#include "opaque_part.h"

#include <array>
#include <string>
#include <cstddef>
#include <algorithm>
#include <string_view>

namespace nucleus::xml {

struct declaration_kind
{
    std::string_view start;
    bool             holds_value;
    bool             holds_external_id;
};

inline constexpr declaration_kind doctype_head{"<!DOCTYPE", false, true};
inline constexpr declaration_kind no_declaration{"", false, false};

// XML 1.0, markupdecl: https://www.w3.org/TR/xml/#NT-markupdecl, without the attribute list, which the reader refuses.
inline constexpr std::array<declaration_kind, 3> declaration_kinds{{{"<!ELEMENT", false, false}, {"<!ENTITY", true, true}, {"<!NOTATION", false, true}}};

// The fields of a declaration: 'n' is a word, 'l' a literal, and 'S' or 'P' the keyword of an external identifier.
inline std::string shape_of_declaration(std::string_view text)
{
    std::string shape;
    while(!text.empty())
    {
        const bool             literal = is_quotation_mark(text.front());
        const std::string_view field   = text.substr(0, literal ? length_of_part(text) : text.find_first_of(" \t\r\n\"'"));
        if(literal)
            shape += 'l';
        else if(shape == "n" && (field == "SYSTEM" || field == "PUBLIC"))
            shape += field.front();
        else if(!field.empty() && field != "%")
            shape += 'n';
        text.remove_prefix(std::max<std::size_t>(field.size(), 1));
    }
    return shape;
}

// `before` is what the declaration holds in front of the literal. XML 1.0, ExternalID, https://www.w3.org/TR/xml/#NT-ExternalID,
// and EntityDecl, https://www.w3.org/TR/xml/#NT-EntityDecl. A public identifier holds no '<'.
inline bool admits_literal(const declaration_kind &kind, std::string_view before, std::string_view literal)
{
    if(before.empty() || !is_one_of(before.back(), white_space))
        return false;
    const std::string shape = shape_of_declaration(before);
    if(shape == "n")
        return kind.holds_value;
    if(shape == "nP" && literal.find('<') != std::string_view::npos)
        return false;
    return kind.holds_external_id && (shape == "nS" || shape == "nP" || shape == "nPl");
}

// XML 1.0, NDataDecl: https://www.w3.org/TR/xml/#NT-NDataDecl, is all that may follow the last literal.
inline bool is_stray_text(const declaration_kind &kind, std::string_view before, std::string_view rest)
{
    if(is_one_of(rest.front(), " \t\r\n[]>\"'"))
        return false;
    const std::size_t last = before.find_last_not_of(white_space);
    if(last == std::string_view::npos || !is_quotation_mark(before[last]))
        return false;
    return !kind.holds_value || !rest.starts_with("NDATA");
}

}

#endif
