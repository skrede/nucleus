#ifndef HPP_GUARD_NUCLEUS_TOKENIZER_FALLBACK_ARMS_H
#define HPP_GUARD_NUCLEUS_TOKENIZER_FALLBACK_ARMS_H

#include "nucleus/tokenizer/brace_scan.h"
#include "nucleus/tokenizer/resolve_error.h"

#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/utility/escaped_text.h"

#include <vector>
#include <cstddef>
#include <string_view>

namespace nucleus {

// The first '??' at or after from outside every quoted run, nested ${...} and argument
// list, or npos, also when one of those opened before it never closes.
template<typename text_type>
std::size_t find_fallback_operator(text_type body, std::size_t from = 0)
{
    while(from < body.size())
    {
        if(body.substr(from).starts_with("??"))
            return from;
        if(body[from] == '(')
            from = skip_argument_list(body, from);
        else if(std::size_t const past = skip_nested(body, from); past != from)
            from = past;
        else
            ++from;
    }
    return std::string_view::npos;
}

// Splits body on each '??' find_fallback_operator finds, so a '??' inside an argument
// list does not split, trimming blanks from every arm; a body with none gives one arm.
template<typename text_type>
std::vector<text_type> split_fallback_arms(text_type body)
{
    auto trim = [](text_type s) -> text_type
    {
        auto const first = s.find_first_not_of(" \t");
        if(first == std::string_view::npos)
            return s.substr(0, 0);
        return s.substr(first, s.find_last_not_of(" \t") - first + 1);
    };
    std::vector<text_type> arms;
    std::size_t            start = 0;
    std::size_t            at    = find_fallback_operator(body);
    while(at != std::string_view::npos)
    {
        arms.push_back(trim(body.substr(start, at - start)));
        start = at + 2;
        at    = find_fallback_operator(body, start);
    }
    arms.push_back(trim(body.substr(start)));
    return arms;
}

inline resolve_error pass_one_fallback_error(std::string_view token)
{
    return resolve_error(
            resolve_errc::parse_error,
            nucleus::format("?? is valid only in a token that starts with abs:, rel: or a tree tokenizer category, not in '{}'",
                            escaped_text(token)));
}

inline resolve_error argument_list_error(std::string_view token)
{
    return resolve_error(resolve_errc::parse_error,
                         nucleus::format("tree tokenizer token '{}' takes no argument list", escaped_text(token)));
}

// From the first "${" of arm to the brace that closes it, or to the end of arm when none does.
inline std::string_view nested_token(std::string_view arm)
{
    std::string_view const rest  = arm.substr(arm.find("${"));
    std::size_t const      close = scan_braced_span(rest, 2);
    return close == std::string_view::npos ? rest : rest.substr(0, close + 1);
}

inline resolve_error nested_arm_error(std::string_view arm)
{
    return resolve_error(resolve_errc::parse_error,
                         nucleus::format("nested token '{}' in a fallback arm is not resolved; quote the whole arm to use it as text",
                                         escaped_text(nested_token(arm))));
}

inline resolve_error nested_path_error(std::string_view arm)
{
    return resolve_error(resolve_errc::parse_error,
                         nucleus::format("nested token '{}' in an abs: or rel: path is not resolved; a path is read as written",
                                         escaped_text(nested_token(arm))));
}

// Judges the arms that are never reached too. A first arm that is no path is left to resolve_one_arm.
inline expected<void, resolve_error> refuse_nested_tokens(const std::vector<std::string_view> &arms)
{
    for(std::size_t i = 0; i < arms.size(); ++i)
    {
        std::string_view const arm = arms[i];
        if(arm.find("${") == std::string_view::npos || skip_quoted(arm, 0) == arm.size())
            continue;
        if(arm.starts_with("abs:") || arm.starts_with("rel:"))
            return unexpected(nested_path_error(arm));
        if(i > 0)
            return unexpected(nested_arm_error(arm));
    }
    return {};
}

}

#endif
