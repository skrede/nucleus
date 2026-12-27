#ifndef HPP_GUARD_NUCLEUS_XML_INHERIT_ATTR_RULE_H
#define HPP_GUARD_NUCLEUS_XML_INHERIT_ATTR_RULE_H

#include "xml_reader.h"
#include "reader_faults.h"

#include "nucleus/expected.h"

#include "nucleus/config_source/config_source.h"

#include <pugixml.hpp>

#include <string_view>

namespace nucleus::xml {

// An inherit attribute that is present but empty is neither absence nor the
// opt-out keyword. Left alone it becomes a parent path of "", which is relative,
// so it is joined onto the declaring file's own directory and handed to the
// document factory as if a directory were a document.
inline expected<void, config_source_error>
check_inherit_attr(const document_arena &arena, const pugi::xml_node &element, const pugi::xml_attribute &attribute)
{
    if(std::string_view(attribute.name()) != "inherit" || !std::string_view(attribute.value()).empty())
        return {};
    return unexpected(inherit_without_parent(element.name(), arena.place(document_arena::offset_of(element, attribute))));
}

}

#endif
