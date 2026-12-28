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
