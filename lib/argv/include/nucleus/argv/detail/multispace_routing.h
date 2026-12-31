#ifndef HPP_GUARD_NUCLEUS_ARGV_DETAIL_MULTISPACE_ROUTING_H
#define HPP_GUARD_NUCLEUS_ARGV_DETAIL_MULTISPACE_ROUTING_H

#include "nucleus/error.h"
#include "nucleus/expected.h"

#include "nucleus/detail/message_format.h"

#include "nucleus/config_source/config_source.h"

#include "nucleus/keyspace/key_path.h"

#include <string>
#include <vector>
#include <cstddef>
#include <algorithm>
#include <string_view>

namespace nucleus::argv::detail {

struct multispace_state
{
    std::vector<std::string> args;
    std::vector<std::string> spaces;
};

inline bool is_registered_space(const multispace_state &state, std::string_view segment)
{
    return std::ranges::find(state.spaces, segment) != state.spaces.end();
}

inline std::string registered_space_list(const multispace_state &state)
{
    std::string out;
    for(std::size_t i = 0; i < state.spaces.size(); ++i)
    {
        if(i != 0)
            out += ", ";
        out += state.spaces[i];
    }
    return out;
}

inline config_source_error
unaddressed_flag(const multispace_state &state, std::string_view token, std::string_view first)
{
    return config_source_error{errc::schema_violation,
                               nucleus::detail::message("unaddressed CLI flag '{}': first segment '{}' is not a "
                                                        "registered space name; registered spaces: {}",
                                                        token, first, registered_space_list(state))};
}

inline config_source_error undeclared_flag(std::string_view token, const key_path &path)
{
    return config_source_error{errc::schema_violation, nucleus::detail::message("unknown CLI flag '{}' maps to undeclared key '{}'", token, path.str())};
}

inline std::string stored_undeclared_flag(std::string_view token, const key_path &path)
{
    return nucleus::detail::message("unknown CLI flag '{}'; lenient mode -- stored as string at '{}'", token, path.str());
}

inline expected<void, config_source_error>
route_bare_flag(const multispace_state &state, std::string_view token, const key_path &path)
{
    if(path.empty() || !is_registered_space(state, path.front()))
        return unexpected(unaddressed_flag(state, token, path.empty() ? std::string_view{} : std::string_view{path.front()}));
    // normalize_arg reads a flag with no value as "true", so only the raw token's `=` tells a
    // value attached to a bare space name, which has no key to bind to, from a presence flag.
    if(token.find('=') != std::string_view::npos)
        return unexpected(config_source_error{errc::schema_violation,
                                              nucleus::detail::message("CLI flag '{}' attaches a value to the bare space "
                                                                       "name '{}': a space name is addressing, not an "
                                                                       "assignable key",
                                                                       token, path.front())});
    return {};
}

}

#endif
