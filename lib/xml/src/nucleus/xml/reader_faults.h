#ifndef HPP_GUARD_NUCLEUS_XML_READER_FAULTS_H
#define HPP_GUARD_NUCLEUS_XML_READER_FAULTS_H

#include "nucleus/error.h"
#include "nucleus/format.h"

#include "nucleus/config_source/config_source.h"

#include <cstddef>
#include <string_view>

namespace nucleus::xml {

inline config_source_error nested_too_deep(std::size_t limit, std::string_view path)
{
    return {errc::malformed_source, nucleus::format("element nesting exceeds the depth cap ({}) at '{}'", limit, path)};
}

inline config_source_error mixed_content(std::string_view element, std::string_view neighbors)
{
    return {errc::malformed_source, nucleus::format("element '{}' mixes character data with {}; "
                                                    "mixed content is not a supported configuration shape",
                                                    element, neighbors)};
}

inline config_source_error text_in_container(std::string_view path)
{
    return {errc::malformed_source, nucleus::format("element '{}' is a declared container but carries only character data", path)};
}

inline config_source_error duplicate_attribute(std::string_view name, std::string_view element)
{
    return {errc::malformed_source, nucleus::format("duplicate attribute '{}' on element '{}': "
                                                    "the same attribute appears more than once on this element",
                                                    name, element)};
}

inline config_source_error misplaced_inherit(std::string_view element)
{
    return {errc::malformed_source, nucleus::format("inherit attribute is not permitted on element '{}'; "
                                                    "it is only valid on the document root element",
                                                    element)};
}

inline config_source_error misplaced_extend(std::string_view element)
{
    return {errc::malformed_source, nucleus::format("extend attribute is not permitted on element '{}'; "
                                                    "it is only valid on a primary-keyed container instance",
                                                    element)};
}

inline config_source_error duplicate_key(std::string_view key, std::string_view container)
{
    return {errc::malformed_source, nucleus::format("duplicate primary-key value '{}' in container '{}': "
                                                    "the same key value appears more than once in this document",
                                                    key, container)};
}

}

#endif
