#ifndef HPP_GUARD_NUCLEUS_TOKENIZER_FALLBACK_ARMS_H
#define HPP_GUARD_NUCLEUS_TOKENIZER_FALLBACK_ARMS_H

#include "nucleus/tokenizer/brace_scan.h"
#include "nucleus/tokenizer/resolve_error.h"

#include "nucleus/format.h"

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
            nucleus::format("?? is the tree-reference (pass-2) fallback operator; pass-1 token '{}' cannot use it",
                            escaped_text(token)));
}

}

#endif
