#ifndef HPP_GUARD_NUCLEUS_ARGV_DETAIL_ARGV_KEY_RENDER_H
#define HPP_GUARD_NUCLEUS_ARGV_DETAIL_ARGV_KEY_RENDER_H

#include "nucleus/argv/cli_surface.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"

#include "nucleus/detail/flat_anchor.h"
#include "nucleus/detail/message_format.h"

#include "nucleus/schema/cli_flag.h"

#include "nucleus/keyspace/key_path.h"

#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>
#include <string_view>

namespace nucleus::argv::detail {

// What the flags of one artifact share. `bracketed` tells that no reader takes a plain ordinal, and `keyed` is the container with the
// primary key, empty where none is known.
struct flag_spelling
{
    bool          bracketed;
    key_path      keyed;
    key_path      anchor;
    cli_delimiter delimiter;
    std::string   space_name;
};

// The recognizer reads the ordinal of a list element, and that of the container with the primary key, in brackets only.
inline bool takes_bracket(const key_path &concrete, std::size_t position, const flag_spelling &spelling)
{
    const std::size_t depth = position + 1;
    if(spelling.bracketed || depth == concrete.size())
        return true;
    return depth == spelling.keyed.size() && nucleus::detail::flat_anchor_matches(concrete, spelling.keyed);
}

inline expected<void, error> check_segments(const key_path &concrete)
{
    for(const std::string &segment : concrete.segments())
        if(const std::string_view base = key_path::base_name(segment); base.find_first_not_of("0123456789") == std::string_view::npos)
            return unexpected(error{errc::malformed_source, nucleus::detail::message("argv render: key '{}' has the segment '{}' of digits only, which a flag reads as an ordinal", concrete.str(), base)});
    return {};
}

// An ordinal that leads a flag counts the last segment of the anchor and has no name to carry a bracket.
inline expected<void, error> check_anchor(const key_path &concrete, const flag_spelling &spelling)
{
    const std::vector<std::string> &fixed = spelling.anchor.segments();
    for(std::size_t i = 0; i < fixed.size(); ++i)
    {
        const std::string &segment = concrete.segments()[i];
        if(key_path::is_indexed_segment(fixed[i]) || !key_path::is_indexed_segment(segment))
            continue;
        if(i + 1 < fixed.size() || takes_bracket(concrete, i, spelling))
            return unexpected(error{errc::malformed_source, nucleus::detail::message("argv render: beneath the anchor '{}' no flag can name '{}' of key '{}'; give the anchor that ordinal or place it further up", spelling.anchor.str(), segment, concrete.str())});
    }
    return {};
}

// `path` ends as `concrete` does; an ordinal that a repeated anchor leaves to the flag leads it as a segment of its own.
inline expected<std::vector<std::string>, error> flag_pieces(const key_path &concrete, const key_path &path, const flag_spelling &spelling)
{
    std::vector<std::string> pieces;
    for(std::size_t i = 0; i < path.size(); ++i)
    {
        const std::string     &segment = path.segments()[i];
        const std::string_view base    = key_path::base_name(segment);
        if(base.find(spelling.delimiter.str()) != std::string_view::npos)
            return unexpected(error{errc::malformed_source, nucleus::detail::message("argv render: key '{}' contains delimiter '{}' inside segment '{}'", path.str(), spelling.delimiter.str(), base)});
        const bool plain = key_path::is_indexed_segment(segment) && !takes_bracket(concrete, concrete.size() + i - path.size(), spelling);
        pieces.emplace_back(plain ? base : std::string_view(segment));
        if(plain)
            pieces.push_back(std::to_string(key_path::ordinal_of(segment)));
    }
    return pieces;
}

// A template may list no flag, so the name is judged apart from the keys.
inline expected<void, error> check_space_name(const flag_spelling &spelling)
{
    const std::string &space_name = spelling.space_name;
    const std::string  delimiter  = spelling.delimiter.str();
    const auto         name       = key_path::parse(space_name);
    if(space_name.empty() || (name && name->size() == 1 && (space_name + delimiter).find(delimiter) == space_name.size()))
        return {};
    return unexpected(error{errc::malformed_source, nucleus::detail::message("argv render: no flag reads back beneath the space name '{}' with the delimiter '{}'", space_name, delimiter)});
}

// The space name is the first piece that the reader finds, so it is split back with the key.
inline bool reads_back(std::vector<std::string> pieces, const flag_spelling &spelling)
{
    if(!spelling.space_name.empty())
        pieces.insert(pieces.begin(), spelling.space_name);
    const std::string                   flag = flag_of(key_path(pieces), spelling.delimiter);
    const std::vector<std::string_view> read = split_flag(std::string_view(flag).substr(2), spelling.delimiter.str());
    const auto                          name = key_path::parse(pieces.front());
    return std::equal(read.begin(), read.end(), pieces.begin(), pieces.end()) && name && name->size() == 1;
}

inline expected<std::string, error> render_argv_key(const key_path &concrete, const key_path &path, const flag_spelling &spelling)
{
    if(auto named = check_segments(concrete); !named)
        return unexpected(named.error());
    if(auto anchored = check_anchor(concrete, spelling); !anchored)
        return unexpected(anchored.error());
    const auto pieces = flag_pieces(concrete, path, spelling);
    if(!pieces)
        return unexpected(pieces.error());
    if(reads_back(*pieces, spelling))
        return flag_of(key_path(*pieces), spelling.delimiter).substr(2);
    const std::string space_name = spelling.space_name.empty() ? "" : nucleus::detail::message(" and the space name '{}'", spelling.space_name);
    return unexpected(error{errc::malformed_source, nucleus::detail::message("argv render: the flag of key '{}' does not read back as that key with the delimiter '{}'{}", concrete.str(), spelling.delimiter.str(), space_name)});
}

}

#endif
