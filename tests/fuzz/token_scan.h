#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_TOKEN_SCAN_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_TOKEN_SCAN_H

#include <vector>
#include <cstddef>
#include <string_view>

namespace nucleus::fuzz {

struct scanned_token
{
    std::string_view body;
    bool             closed;
};

// One past the quoted run that opens at open, or npos when it never closes.
inline std::size_t behind_quotes(std::string_view text, std::size_t open)
{
    const std::size_t close = text.find(text[open], open + 1);
    return close == std::string_view::npos ? close : close + 1;
}

// Written from the documented grammar and without the library's scanners, so the two can disagree: inside a token a quoted
// run is text, a nested token closes before the one around it, and a brace alone opens nothing.
inline std::size_t behind_token(std::string_view text, std::size_t open)
{
    std::size_t unclosed = 0;
    for(std::size_t at = open; at < text.size();)
    {
        if(text.substr(at).starts_with("${"))
        {
            ++unclosed;
            at += 2;
        }
        else if(text[at] == '\'' || text[at] == '"')
            at = behind_quotes(text, at);
        else if(text[at++] == '}' && --unclosed == 0)
            return at;
    }
    return std::string_view::npos;
}

inline std::vector<scanned_token> scanned_tokens(std::string_view text)
{
    std::vector<scanned_token> tokens;
    for(std::size_t open = text.find("${"); open != std::string_view::npos; open = text.find("${"))
    {
        const std::size_t behind = behind_token(text, open);
        if(behind == std::string_view::npos)
        {
            tokens.push_back({text.substr(open + 2), false});
            break;
        }
        tokens.push_back({text.substr(open + 2, behind - open - 3), true});
        text.remove_prefix(behind);
    }
    return tokens;
}

// One past the quoted run or nested token that opens at at, at itself when neither does, or npos when it never closes.
inline std::size_t behind_run(std::string_view text, std::size_t at)
{
    if(text.substr(at).starts_with("${"))
        return behind_token(text, at);
    return text[at] == '\'' || text[at] == '"' ? behind_quotes(text, at) : at;
}

// One past the list that opens at open, or npos when it never closes.
inline std::size_t behind_list(std::string_view text, std::size_t open)
{
    std::size_t unclosed = 0;
    for(std::size_t at = open; at < text.size();)
    {
        if(const std::size_t behind = behind_run(text, at); behind != at)
        {
            at = behind;
            continue;
        }
        if(text[at] == '(')
            ++unclosed;
        else if(text[at] == ')' && --unclosed == 0)
            return at + 1;
        ++at;
    }
    return std::string_view::npos;
}

inline std::string_view without_blanks(std::string_view text)
{
    const std::size_t first = text.find_first_not_of(" \t");
    return first == std::string_view::npos ? std::string_view{} : text.substr(first, text.find_last_not_of(" \t") - first + 1);
}

// The arms of a token's body; a quoted run, a nested token or a list that never closes holds the rest of it.
inline std::vector<std::string_view> scanned_arms(std::string_view body)
{
    std::vector<std::string_view> arms;
    std::size_t                   start = 0;
    for(std::size_t at = 0; at < body.size();)
    {
        if(body.substr(at).starts_with("??"))
        {
            arms.push_back(without_blanks(body.substr(start, at - start)));
            at += 2;
            start = at;
            continue;
        }
        const std::size_t behind = body[at] == '(' ? behind_list(body, at) : behind_run(body, at);
        at                       = behind == at ? at + 1 : behind;
    }
    arms.push_back(without_blanks(body.substr(start)));
    return arms;
}

inline bool is_one_quoted_run(std::string_view arm)
{
    return (arm.starts_with('\'') || arm.starts_with('"')) && behind_quotes(arm, 0) == arm.size();
}

// Reads quotes from the start of the text, also outside a token, where the grammar gives them no meaning.
inline bool quotes_a_dollar(std::string_view text)
{
    std::size_t open = text.find_first_of("'\"");
    while(open != std::string_view::npos)
    {
        const std::size_t behind = behind_quotes(text, open);
        if(text.substr(open, behind - open).find('$') != std::string_view::npos)
            return true;
        open = text.find_first_of("'\"", behind);
    }
    return false;
}

}

#endif
