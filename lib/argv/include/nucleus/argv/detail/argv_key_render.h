#ifndef HPP_GUARD_NUCLEUS_ARGV_DETAIL_ARGV_KEY_RENDER_H
#define HPP_GUARD_NUCLEUS_ARGV_DETAIL_ARGV_KEY_RENDER_H

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/detail/flat_anchor.h"

#include "nucleus/schema/cli_flag.h"

#include "nucleus/keyspace/key_path.h"

#include <string>
#include <cstddef>
#include <string_view>

namespace nucleus::argv::detail {

// The recognizer reads the ordinal of a list element, and that of the container with the primary key, in brackets only.
inline bool takes_bracket(const key_path &concrete, std::size_t position, const key_path &keyed)
{
    const std::size_t depth = position + 1;
    return depth == concrete.size() || (depth == keyed.size() && nucleus::detail::flat_anchor_matches(concrete, keyed));
}

// `path` ends as `concrete` does; an ordinal that a repeated anchor leaves to the flag leads it as a segment of its own.
inline expected<std::string, error>
render_argv_key(const key_path &concrete, const key_path &path, const key_path &keyed, const cli_delimiter &delimiter)
{
    std::string rendered;
    for(std::size_t i = 0; i < path.size(); ++i)
    {
        const std::string     &segment = path.segments()[i];
        const std::string_view base    = key_path::base_name(segment);
        if(base.find(delimiter.str()) != std::string_view::npos)
            return unexpected(error{errc::malformed_source, nucleus::format("argv render: key '{}' contains delimiter '{}' inside segment '{}'", path.str(), delimiter.str(), base)});
        if(!rendered.empty())
            rendered.append(delimiter.str());
        rendered.append(base);
        if(!key_path::is_indexed_segment(segment))
            continue;
        if(takes_bracket(concrete, concrete.size() + i - path.size(), keyed))
            rendered.append(segment, base.size());
        else
            rendered.append(delimiter.str()).append(std::to_string(key_path::ordinal_of(segment)));
    }
    return rendered;
}

}

#endif
