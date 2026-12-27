#ifndef HPP_GUARD_NUCLEUS_XML_EXTEND_ATTR_RULE_H
#define HPP_GUARD_NUCLEUS_XML_EXTEND_ATTR_RULE_H

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/config_source/config_source.h"

#include <string_view>

namespace nucleus::xml {

inline expected<extend_strength, config_source_error> extend_strength_of(std::string_view value, std::string_view element)
{
    if(value == "narrow")
        return extend_strength::narrow;
    if(value == "wide")
        return extend_strength::wide;
    return unexpected(config_source_error{errc::malformed_source, nucleus::format("unknown extend value '{}' on element '{}'; "
                                                                                  "expected \"narrow\" or \"wide\"",
                                                                                  value, element)});
}

}

#endif
