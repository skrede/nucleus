#ifndef HPP_GUARD_NUCLEUS_COMPLETION_PROGRAM_TOKEN_H
#define HPP_GUARD_NUCLEUS_COMPLETION_PROGRAM_TOKEN_H

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/schema/cli_flag.h"

#include "nucleus/keyspace/key_path.h"

#include "nucleus/utility/escaped_text.h"

#include <string>
#include <cstdint>
#include <utility>
#include <algorithm>
#include <string_view>

namespace nucleus {

// Classified by explicit ASCII ranges rather than <cctype>: the classifiers are
// locale-sensitive, and a locale that widened the accepted set would widen a
// trust boundary along with it.
inline bool is_program_token_lead(char c)
{
    const auto byte = static_cast<std::uint8_t>(c);
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || (byte >= '0' && byte <= '9') || c == '_';
}

inline bool is_program_token_char(char c)
{
    return is_program_token_lead(c) || c == '.' || c == '-';
}

// The generated script writes the program name at shell command position with no
// quoting, so the accepted grammar is a bare command token and nothing else --
// every path separator, whitespace character and shell metacharacter is refused
// before any script text exists. The first byte is held narrower than the rest:
// `complete -F fn <prog>` and `#compdef <prog>` both read a leading '-' as an
// option of the command the name was meant to occupy, and a leading '.' names a
// path reference rather than a command.
inline expected<void, error> check_program_token(std::string_view prog)
{
    const bool opens_as_command = !prog.empty() && is_program_token_lead(prog.front());
    if(opens_as_command && std::ranges::all_of(prog, is_program_token_char))
        return {};
    return unexpected(error{errc::malformed_source,
                            nucleus::format("program name '{}' is not a bare command token: a program "
                                            "name opens with a letter, digit or '_' and carries only "
                                            "letters, digits, '.', '_' and '-' (it reaches shell "
                                            "command position unquoted)",
                                            escaped_text(prog))});
}

inline bool is_space_segment(std::string_view segment)
{
    return !segment.empty() && is_program_token_lead(segment.front()) && std::ranges::all_of(segment, is_program_token_char);
}

// A flag splits at the first delimiter from the left, which can begin inside the name: `a-` before `--` reads as `a`.
inline expected<void, error> check_name_ends_at_delimiter(std::string_view space_name, const std::string &delimiter)
{
    if((std::string(space_name) + delimiter).find(delimiter) == space_name.size())
        return {};
    return unexpected(error{errc::malformed_source,
                            nucleus::format("space name '{}' does not end at the first delimiter '{}' of a flag that it "
                                            "leads; choose another space name or delimiter",
                                            escaped_text(space_name), escaped_text(delimiter))});
}

// The multi-space argv source routes a flag by its first segment, and the argv renderer refuses any other space name. The name
// lands in the same emitted word list as the flags, which a shell expands, and the path parser never constrains the bytes of a
// segment, so it is held to the bare command-token grammar.
inline expected<key_path, error> check_space_name(std::string_view space_name, const cli_delimiter &delimiter)
{
    if(space_name.empty())
        return key_path{};
    auto parsed = key_path::parse(space_name);
    if(parsed && parsed->size() == 1 && is_space_segment(parsed->front()))
    {
        if(auto valid = check_name_ends_at_delimiter(space_name, delimiter.str()); !valid)
            return unexpected(std::move(valid).error());
        return *std::move(parsed);
    }
    return unexpected(error{errc::malformed_source,
                            nucleus::format("space name '{}' is not one segment that is a bare command token: it "
                                            "opens with a letter, digit or '_' and carries only letters, digits, "
                                            "'.', '_' and '-'",
                                            escaped_text(space_name))});
}

}

#endif
