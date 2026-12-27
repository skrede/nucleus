#ifndef HPP_GUARD_NUCLEUS_XML_EXTEND_ATTR_RULE_H
#define HPP_GUARD_NUCLEUS_XML_EXTEND_ATTR_RULE_H

#include "xml_reader.h"
#include "reader_faults.h"

#include "nucleus/expected.h"

#include "nucleus/config_source/config_source.h"

#include <pugixml.hpp>

#include <string>
#include <string_view>

namespace nucleus::xml {

inline expected<extend_strength, config_source_error>
extend_strength_of(const document_arena &arena, const pugi::xml_node &element, const pugi::xml_attribute &extend)
{
    const std::string_view value = extend.value();
    if(value == "narrow")
        return extend_strength::narrow;
    if(value == "wide")
        return extend_strength::wide;
    return unexpected(unknown_extend(value, element.name(), arena.place(document_arena::offset_of(element, extend))));
}

inline expected<void, config_source_error>
record_extend(const document_arena &arena, const pugi::xml_node &instance, const std::string &container, std::string_view key, config_source_batch &batch)
{
    const pugi::xml_attribute extend = instance.attribute("extend");
    if(!extend)
        return {};
    const expected<extend_strength, config_source_error> strength = extend_strength_of(arena, instance, extend);
    if(!strength)
        return unexpected(strength.error());
    batch.dispositions.push_back({container, std::string(key), strength.value()});
    return {};
}

}

#endif
