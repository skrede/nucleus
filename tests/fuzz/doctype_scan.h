#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_DOCTYPE_SCAN_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_DOCTYPE_SCAN_H

#include "fuzz/markup_cursor.h"
#include "fuzz/scanned_document.h"

#include <set>
#include <cstddef>
#include <string_view>

namespace nucleus::fuzz {

inline void note_doctype_faults(const markup_cursor &rest, std::set<std::string_view> &faults)
{
    if(rest.at_declaration())
        faults.insert(fault::misplaced_declaration);
    if(rest.at("<!["))
        faults.insert(fault::conditional_section);
    if(rest.at("<!ATTLIST"))
        faults.insert(fault::attribute_list);
    if(rest.at_parameter_reference())
        faults.insert(fault::parameter_reference);
}

// A literal runs from any quotation mark to the next equal one, wherever it stands.
inline bool skip_opaque(markup_cursor &rest)
{
    if(rest.at("<!--"))
        rest.take_between("<!--", "-->");
    else if(rest.at("<?"))
        rest.take_between("<?", "?>");
    else if(rest.at("\"") || rest.at("'"))
        rest.take_quoted();
    else
        return false;
    return true;
}

// Takes a DOCTYPE to its '>': https://www.w3.org/TR/xml/#NT-doctypedecl
inline void scan_doctype(markup_cursor &rest, std::set<std::string_view> &faults)
{
    std::size_t open = 1;
    rest.take("<!DOCTYPE");
    while(open > 0 && !rest.broken())
    {
        note_doctype_faults(rest, faults);
        if(rest.at_end())
            rest.break_off();
        else if(!skip_opaque(rest))
        {
            if(rest.at("<!"))
                ++open;
            else if(rest.at(">"))
                --open;
            rest.skip_character();
        }
    }
}

}

#endif
