#include "nucleus/tokenizer/brace_scan.h"
#include "nucleus/tokenizer/token_head.h"
#include "nucleus/tokenizer/token_lexer.h"

#include <set>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace nucleus {

namespace {

void skip_ws(std::string_view body, std::size_t &i)
{
    while(i < body.size() && (body[i] == ' ' || body[i] == '\t'))
        ++i;
}

// Reads one scalar from i, stopping before a top-level character in `stops`. Quotes
// group and protect a literal and are stripped, so '' is the empty string; a nested
// ${...} is copied unchanged, quotes included, and lexes its own arguments when it
// resolves; a balanced (...) run survives. Only bare boundary whitespace is trimmed.
expected<std::string, resolve_error> read_scalar(std::string_view body, std::size_t &i,
                                                 std::string_view stops)
{
    std::string  current;
    std::size_t  significant_end = 0;
    std::int32_t paren_depth     = 0;

    auto keep = [&](std::string_view s)
    { current += s; significant_end = current.size(); };

    while(i < body.size())
    {
        if(std::size_t const past = skip_quoted(body, i); past != i)
        {
            if(past == std::string_view::npos)
                return parse_failure("unterminated quote in token argument value");
            if(std::string_view const run = body.substr(i + 1, past - i - 2); !run.empty())
                keep(run);
            i = past;
            continue;
        }
        if(body.substr(i).starts_with("${"))
        {
            std::size_t const close = scan_braced_span(body, i + 2);
            if(close == std::string_view::npos)
                return parse_failure("unterminated ${ in token argument value");
            keep(body.substr(i, close + 1 - i));
            i = close + 1;
            continue;
        }
        char const c = body[i];
        if(c == '(')
            ++paren_depth;
        else if(c == ')' && paren_depth > 0)
            --paren_depth;
        else if(paren_depth == 0 && stops.find(c) != std::string_view::npos)
            break;
        if(c != ' ' && c != '\t')
            keep(body.substr(i, 1));
        else if(!current.empty())
            current += c;
        ++i;
    }
    current.resize(significant_end);
    return current;
}

// Reads the argument name up to the top-level '='. Trims surrounding whitespace;
// rejects an empty name or a missing '='.
expected<std::string, resolve_error> read_arg_name(std::string_view body, std::size_t &i)
{
    std::size_t const start = i;
    while(i < body.size() && body[i] != '=' && body[i] != ',' && body[i] != ')')
        ++i;
    if(i >= body.size() || body[i] != '=')
        return parse_failure("expected name=value in token argument list");
    std::string_view const raw = body.substr(start, i - start);
    ++i; // consume '='
    auto first = raw.find_first_not_of(" \t");
    if(first == std::string_view::npos)
        return parse_failure("empty argument name in token argument list");
    auto last = raw.find_last_not_of(" \t");
    return std::string(raw.substr(first, last - first + 1));
}

// Reads the scalars of a list whose '[' stands at i, up to and over its ']'.
expected<std::vector<std::string>, resolve_error> read_list(std::string_view body, std::size_t &i)
{
    std::vector<std::string> elements;
    skip_ws(body, ++i);
    if(i < body.size() && body[i] == ']')
    {
        ++i;
        return elements;
    }
    for(;;)
    {
        auto element = read_scalar(body, i, ",]");
        if(!element)
            return unexpected(std::move(element).error());
        elements.push_back(std::move(element).value());
        skip_ws(body, i);
        if(i >= body.size())
            return parse_failure("token argument list is not closed");
        char const separator = body[i++];
        if(separator == ']')
            return elements;
        if(separator != ',')
            return parse_failure("expected ',' or ']' in list argument value");
    }
}

// Reads one `name = value` argument. A value beginning with '[' is a list whose
// elements are scalars; otherwise it is a single scalar. A '[' is a list opener
// only as the first non-space character of a value -- elsewhere it is literal.
expected<token_argument, resolve_error> read_arg(std::string_view body, std::size_t &i)
{
    auto name = read_arg_name(body, i);
    if(!name)
        return unexpected(std::move(name).error());

    token_argument arg;
    arg.name = std::move(name).value();
    skip_ws(body, i);

    if(i < body.size() && body[i] == '[')
    {
        auto elements = read_list(body, i);
        if(!elements)
            return unexpected(std::move(elements).error());
        arg.values  = std::move(elements).value();
        arg.is_list = true;
        return arg;
    }

    auto value = read_scalar(body, i, ",)");
    if(!value)
        return unexpected(std::move(value).error());
    arg.values.push_back(std::move(value).value());
    return arg;
}

// Parses the named argument list between the open paren and the matching close
// paren: comma-separated `name=value` pairs (a value may be a `[ ... ]` list).
// An empty list `()` yields no arguments. Positional arguments are no longer a
// valid form -- a value with no `name=` is a parse error.
expected<std::vector<token_argument>, resolve_error> parse_args(std::string_view body,
                                                                std::size_t      open_paren)
{
    std::vector<token_argument> args;
    std::set<std::string>       names;
    std::size_t                 i = open_paren + 1;
    skip_ws(body, i);
    if(i < body.size() && body[i] == ')')
    {
        ++i;
        if(i != body.size())
            return parse_failure("stray content after token argument list");
        return args;
    }
    for(;;)
    {
        auto arg = read_arg(body, i);
        if(!arg)
            return unexpected(std::move(arg).error());
        if(!names.insert(arg.value().name).second)
            return parse_failure("duplicate argument '" + arg.value().name + "' in token call");
        args.push_back(std::move(arg).value());
        skip_ws(body, i);
        if(i >= body.size())
            return parse_failure("token argument list is not closed");
        if(body[i] == ',')
        {
            ++i;
            continue;
        }
        if(body[i] == ')')
        {
            ++i;
            if(i != body.size())
                return parse_failure("stray content after token argument list");
            return args;
        }
        return parse_failure("expected ',' or ')' in token argument list");
    }
}

}

expected<lexed_token, resolve_error> lex_token(std::string_view token)
{
    auto body = strip_braces(token);
    if(!body)
        return unexpected(std::move(body).error());

    auto head = parse_head(body.value());
    if(!head)
        return unexpected(std::move(head).error());

    lexed_token out;
    out.category = std::string(head.value().category);
    out.name     = std::string(head.value().name);

    if(head.value().paren_pos == std::string_view::npos)
        return out;

    out.is_function = true;
    auto args       = parse_args(body.value(), head.value().paren_pos);
    if(!args)
        return unexpected(std::move(args).error());
    out.args = std::move(args).value();
    return out;
}

}
