#ifndef HPP_GUARD_NUCLEUS_TOKENIZER_TOKEN_HEAD_H
#define HPP_GUARD_NUCLEUS_TOKENIZER_TOKEN_HEAD_H

#include "nucleus/tokenizer/resolve_error.h"

#include "nucleus/expected.h"

#include "nucleus/utility/display_controls.h"

#include <cstddef>
#include <string_view>

namespace nucleus {

inline unexpected<resolve_error> parse_failure(std::string_view text)
{
    return unexpected(resolve_error(resolve_errc::parse_error, detail::displayed_text(text)));
}

inline expected<std::string_view, resolve_error> strip_braces(std::string_view token)
{
    if(token.size() < 3 || !token.starts_with("${") || !token.ends_with("}"))
        return parse_failure("token is not enclosed in ${...}");
    return token.substr(2, token.size() - 3);
}

struct head_parse
{
    std::string_view category;
    std::string_view name;
    std::size_t      paren_pos;
};

// The head of an abs: or rel: body. It has no function form, so paren_pos is always npos.
inline expected<head_parse, resolve_error> parse_scheme_head(std::string_view body)
{
    std::size_t const colon = body.find(':');
    if(colon + 1 == body.size())
        return parse_failure("scheme ref body is empty after ':'");
    return head_parse{body.substr(0, colon), body.substr(colon + 1), std::string_view::npos};
}

// Supported nesting shapes (recursive-to-fixpoint, resolved before this lexer
// runs on a flat head):
//
//   - Head-of-field nesting: `${cat.${x}}` -- the inner `${x}` resolves first,
//     producing a flat `${cat.value}` field token that this lexer then parses.
//     The resolver flattens this before calling lex_token (resolver_scope).
//   - Function-argument nesting: `${f.g(${b})}` -- the inner `${b}` lives inside
//     an argument list and is preserved here verbatim, then resolved per argument
//     by the resolver. parse_args keeps it as one literal argument.
//
// NOT supported: a dynamically-named function, where a nested `${...}` forms the
// function NAME ahead of a top-level '(' (e.g. `${cat.${x}(args)}`). The head is
// never pre-flattened in that case, so the nested token would reach this lexer as
// a literal function name. That is rejected here as a clean, named parse error
// rather than dispatched with an unresolved `${...}` name.

// Splits the body head into (category, name) and locates the first '(' (or npos
// for field form). Rejects an empty category, an empty name, a name that still
// carries a dot (a multi-dot head is malformed), and a dynamically-named function.
// Colon-scheme heads (abs: / rel:) are recognized before the dot-check.
inline expected<head_parse, resolve_error> parse_head(std::string_view body)
{
    if(body.starts_with("abs:") || body.starts_with("rel:"))
        return parse_scheme_head(body);

    std::size_t const dot = body.find('.');
    if(dot == std::string_view::npos || dot == 0)
        return parse_failure("token body is missing a category.name head");

    std::size_t const      paren    = body.find('(', dot + 1);
    std::size_t const      name_end = paren == std::string_view::npos ? body.size() : paren;
    std::string_view const name     = body.substr(dot + 1, name_end - dot - 1);
    if(name.empty() || name.find('.') != std::string_view::npos)
        return parse_failure("token name is empty or contains a dot");
    if(name.find("${") != std::string_view::npos)
        return parse_failure("dynamically-named functions are not supported: "
                             "a nested ${...} may not form a function name");
    return head_parse{body.substr(0, dot), name, paren};
}

}

#endif
