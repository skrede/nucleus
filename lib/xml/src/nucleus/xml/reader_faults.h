#ifndef HPP_GUARD_NUCLEUS_XML_READER_FAULTS_H
#define HPP_GUARD_NUCLEUS_XML_READER_FAULTS_H

#include "nucleus/error.h"
#include "nucleus/format.h"

#include "nucleus/config_source/config_source.h"

#include "nucleus/utility/display_controls.h"

#include <cstddef>
#include <string_view>

namespace nucleus::xml {

inline config_source_error malformed_at(std::string_view place, std::string_view reason)
{
    return {errc::malformed_source, nucleus::format("{}, at {}", reason, place)};
}

inline config_source_error nested_too_deep(std::size_t limit, std::string_view path, std::string_view place)
{
    return malformed_at(place, nucleus::format("element nesting exceeds the depth cap ({}) at '{}'", limit, detail::displayed_text(path)));
}

inline config_source_error path_too_long(std::size_t limit, std::string_view place)
{
    return malformed_at(place, nucleus::format("a key path exceeds the length cap ({} characters)", limit));
}

inline config_source_error mixed_content(std::string_view element, std::string_view neighbors, std::string_view place)
{
    return malformed_at(place, nucleus::format("element '{}' mixes character data with {}; "
                                               "mixed content is not a supported configuration shape",
                                               detail::displayed_text(element), neighbors));
}

inline config_source_error text_in_container(std::string_view path, std::string_view place)
{
    return malformed_at(place, nucleus::format("element '{}' is a declared container but carries only character data", detail::displayed_text(path)));
}

inline config_source_error empty_repeated_element(std::string_view path, std::string_view place)
{
    return malformed_at(place, nucleus::format("the repeated element '{}' is empty", detail::displayed_text(path)));
}

inline config_source_error text_in_named_root(std::string_view element, std::string_view place)
{
    return malformed_at(place, nucleus::format("xml source: named-space root element '{}' carries character "
                                               "data with no representable key",
                                               detail::displayed_text(element)));
}

inline config_source_error unexpected_root(std::string_view expected_name, std::string_view element, std::string_view place)
{
    return malformed_at(place, nucleus::format("xml source: expected root element '{}', found '{}'", detail::displayed_text(expected_name), detail::displayed_text(element)));
}

inline config_source_error second_root(std::string_view first, std::string_view first_place, std::string_view second, std::string_view second_place)
{
    return {errc::malformed_source,
            nucleus::format("xml source: document has more than one root element ('{}' at {} and '{}' at {})",
                            detail::displayed_text(first), first_place, detail::displayed_text(second), second_place)};
}

inline config_source_error given_twice(std::string_view path, std::string_view first, std::string_view second)
{
    return {errc::malformed_source, nucleus::format("'{}' is given twice, at {} and {}", detail::displayed_text(path), first, second)};
}

inline config_source_error duplicate_key(std::string_view key, std::string_view container, std::string_view first, std::string_view second)
{
    return {errc::malformed_source, nucleus::format("duplicate primary-key value '{}' in container '{}', at {} and {}", detail::displayed_text(key), detail::displayed_text(container), first, second)};
}

inline config_source_error misplaced_inherit(std::string_view element, std::string_view place)
{
    return malformed_at(place, nucleus::format("inherit attribute is not permitted on element '{}'; "
                                               "it is only valid on the document root element",
                                               detail::displayed_text(element)));
}

inline config_source_error inherit_without_parent(std::string_view element, std::string_view place)
{
    return malformed_at(place, nucleus::format("inherit attribute on element '{}' names no parent; an inherit attribute "
                                               "must name a parent document or carry the opt-out keyword 'none' "
                                               "(an empty value would resolve to the declaring file's own directory)",
                                               detail::displayed_text(element)));
}

inline config_source_error misplaced_extend(std::string_view element, std::string_view place)
{
    return malformed_at(place, nucleus::format("extend attribute is not permitted on element '{}'; "
                                               "it is only valid on a primary-keyed container instance",
                                               detail::displayed_text(element)));
}

inline config_source_error unknown_extend(std::string_view value, std::string_view element, std::string_view place)
{
    return malformed_at(place, nucleus::format("unknown extend value '{}' on element '{}'; "
                                               "expected \"narrow\" or \"wide\"",
                                               detail::displayed_text(value), detail::displayed_text(element)));
}

}

#endif
