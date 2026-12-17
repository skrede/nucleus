#ifndef HPP_GUARD_NUCLEUS_XML_INSTANCE_KEY_H
#define HPP_GUARD_NUCLEUS_XML_INSTANCE_KEY_H

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/schema/projection.h"

#include "nucleus/config_source/config_source.h"

#include <utility>
#include <string_view>

namespace nucleus {

// The key is judged as it is written, tokens included, because this text becomes the path segment.
inline expected<void, config_source_error>
check_instance_key(const schema_projection &proj, std::string_view container, std::string_view key)
{
    if(key.empty())
        return unexpected(config_source_error{errc::malformed_source,
                                              nucleus::format(
                                                      "explicit empty primary-key value in container '{}': "
                                                      "an empty primary-key value is not a valid identity",
                                                      container)});
    if(auto fault = proj.key_fault(container, key))
        return unexpected(config_source_error{errc::schema_violation, *std::move(fault)});
    return {};
}

}

#endif
