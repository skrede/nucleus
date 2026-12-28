#ifndef HPP_GUARD_NUCLEUS_XML_DOCTYPE_H
#define HPP_GUARD_NUCLEUS_XML_DOCTYPE_H

#include "opaque_part.h"
#include "document_text.h"
#include "doctype_literal.h"

#include <string>
#include <cstddef>
#include <optional>
#include <algorithm>
#include <string_view>

namespace nucleus::xml {

// XML 1.0, PEReference: https://www.w3.org/TR/xml/#NT-PEReference
inline bool is_parameter_entity_reference(std::string_view text)
{
    return text.size() > 1 && text.front() == '%' && starts_name(text[1]);
}

inline const declaration_kind &kind_of_declaration(std::string_view markup)
{
    const auto starts = [markup](const declaration_kind &kind)
    {
        const std::string_view behind = markup.substr(std::min(kind.start.size(), markup.size()));
        return markup.starts_with(kind.start) && !behind.empty() && is_one_of(behind.front(), " \t\r\n>%\"'");
    };
    const auto found = std::ranges::find_if(declaration_kinds, starts);
    return found == declaration_kinds.end() ? no_declaration : *found;
}

// Why the reader refuses the markup at the front of `rest`, or nothing.
inline std::optional<std::string_view> refused_in_doctype(std::string_view rest)
{
    // XML 1.0, conditionalSect: https://www.w3.org/TR/xml/#NT-conditionalSect. Only an external subset may hold one.
    if(rest.starts_with("<!["))
        return "a conditional section ('<![') is not allowed in the DOCTYPE of a document; remove it";
    // XML 1.0, AttlistDecl: https://www.w3.org/TR/xml/#NT-AttlistDecl
    if(rest.starts_with("<!ATTLIST"))
        return "an attribute-list declaration ('<!ATTLIST') is not supported; write each attribute at its element";
    if(is_parameter_entity_reference(rest))
        return "a reference to a parameter entity is not expanded, so its declarations would be lost; write them out in its place";
    if(rest.starts_with("<!") && !rest.starts_with("<!--") && kind_of_declaration(rest).start.empty())
        return "a declaration in a DOCTYPE starts with '<!ELEMENT', '<!ENTITY' or '<!NOTATION'; correct this one or remove it";
    return std::nullopt;
}

struct open_declaration
{
    declaration_kind kind;
    std::size_t      start;
};

inline open_declaration declaration_behind(const open_declaration &open, std::string_view rest, std::size_t offset)
{
    if(rest.starts_with("<!") && !rest.starts_with("<!--"))
    {
        const declaration_kind &kind = kind_of_declaration(rest);
        return {kind, offset + kind.start.size()};
    }
    return is_one_of(rest.front(), "[]>") ? open_declaration{no_declaration, offset + 1} : open;
}

// Why the front of `rest` may not stand in the open declaration behind `before`, or nothing.
inline std::optional<std::string_view> refused_in_declaration(const declaration_kind &kind, std::string_view before, std::string_view rest)
{
    if(is_quotation_mark(rest.front()) && !admits_literal(kind, before, rest.substr(0, length_of_part(rest))))
        return "a quotation mark is not allowed here in a DOCTYPE, and it could hide the declarations behind it";
    if(rest.front() == '<' && !kind.start.empty())
        return "'<' is not allowed inside a declaration of a DOCTYPE; end the declaration with '>' before it";
    // XML 1.0, intSubset: https://www.w3.org/TR/xml/#NT-intSubset
    if(kind.start.empty() && !is_one_of(rest.front(), " \t\r\n[]<>"))
        return "no text is allowed between the declarations of a DOCTYPE; it may be a misspelled reference, whose declarations would be lost";
    if(is_stray_text(kind, before, rest))
        return "no text may follow a literal in a DOCTYPE; a quotation mark may be missing before it";
    return std::nullopt;
}

// The first markup in a DOCTYPE by which a document would lose a value without an error. `doctype` starts behind '<!DOCTYPE'.
inline std::optional<text_fault> doctype_fault(std::string_view doctype)
{
    open_declaration open{doctype_head, 0};
    for(std::size_t offset = 0; offset < doctype.size();)
    {
        const std::string_view rest = doctype.substr(offset);
        if(const auto reason = refused_in_doctype(rest))
            return text_fault{offset, std::string(*reason)};
        if(const auto reason = refused_in_declaration(open.kind, doctype.substr(open.start, std::max(offset, open.start) - open.start), rest))
            return text_fault{offset, std::string(*reason)};
        open = declaration_behind(open, rest, offset);
        offset += length_of_part(rest);
    }
    return std::nullopt;
}

}

#endif
