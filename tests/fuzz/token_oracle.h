#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_TOKEN_ORACLE_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_TOKEN_ORACLE_H

#include "fuzz/token_case.h"
#include "fuzz/token_scan.h"
#include "fuzz/refusal_oracle.h"

#include <string>
#include <vector>
#include <cstddef>
#include <optional>
#include <algorithm>
#include <string_view>

namespace nucleus::fuzz {

inline bool holds(std::string_view text, std::string_view part)
{
    return text.find(part) != std::string_view::npos;
}

// Only the second pass has fallback arms, schemes and trimmed blanks, and only the first has functions and nested heads.
// A token that never closes is refused by both.
inline bool reads_alike(const scanned_token &token)
{
    constexpr std::string_view host = "host.";
    if(!token.closed)
        return true;
    if(!token.body.starts_with(host) || token.body == host)
        return false;
    return !holds(token.body, "??") && !holds(token.body, "${") && token.body.find_first_of("/(: \t") == std::string_view::npos;
}

inline bool both_passes_read_alike(const token_case &at)
{
    return !at.echoes && std::ranges::all_of(at.fields, [](std::string_view field)
                                             { return std::ranges::all_of(scanned_tokens(field), reads_alike); });
}

// In any other text, a "${" can form where a substitution meets the text beside it.
inline bool pairs_every_brace(std::string_view text)
{
    for(std::size_t i = 0; i < text.size(); ++i)
    {
        if(text[i] == '$' && !text.substr(i).starts_with("${"))
            return false;
        if(text[i] == '{' && (i == 0 || text[i - 1] != '$'))
            return false;
    }
    return true;
}

// The first pass hands a token of the second to a function as text, and string.replace can put quotes into it.
inline bool replaces_in_a_token(std::string_view text)
{
    const std::size_t call = text.find("string.replace(");
    return call != std::string_view::npos && holds(text.substr(call), "${");
}

inline bool no_token_is_text(const token_case &at)
{
    const std::string_view value = at.fields.front();
    if(at.echoes || !pairs_every_brace(value) || quotes_a_dollar(value) || replaces_in_a_token(value))
        return false;
    return std::ranges::none_of(at.fields.begin() + 1, at.fields.end(), [](std::string_view field)
                                { return field.find_first_of("${") != std::string_view::npos; });
}

inline std::optional<std::string> differential_violation(const token_case &at, const token_outcome &first_pass, const token_outcome &tree)
{
    const bool agree = first_pass.refusal.has_value() == tree.refusal.has_value() && first_pass.values == tree.values;
    if(agree || !both_passes_read_alike(at))
        return std::nullopt;
    return "the two passes disagree: " + shown(first_pass) + " | " + shown(tree);
}

inline std::optional<std::string> leak_violation(const token_case &at, const token_outcome &seen)
{
    const auto value = seen.values.find("a/v");
    if(value == seen.values.end() || !holds(value->second, "${") || !no_token_is_text(at))
        return std::nullopt;
    return "a loaded value holds a token: " + shown(seen);
}

inline bool names_a_path(const scanned_token &token)
{
    return token.body.starts_with("abs:") || token.body.starts_with("rel:");
}

inline bool holds_a_refused_arm(const scanned_token &token)
{
    return token.closed && std::ranges::any_of(scanned_arms(token.body), [](std::string_view arm)
                                               { return holds(arm, "${") && !is_one_quoted_run(arm); });
}

// The first pass leaves only a token that names a path alone; beside any other, the second reads a text that the first has changed.
inline bool has_to_be_refused(std::string_view field)
{
    const std::vector<scanned_token> tokens = scanned_tokens(field);
    return std::ranges::all_of(tokens, names_a_path) && std::ranges::any_of(tokens, holds_a_refused_arm);
}

inline std::optional<std::string> nesting_violation(const token_case &at, const token_outcome &seen)
{
    if(seen.refusal || std::ranges::none_of(at.fields, has_to_be_refused))
        return std::nullopt;
    return "a nested token that has to be refused loads: " + shown(seen);
}

inline std::optional<std::string> size_violation(const token_case &at, const token_outcome &seen)
{
    std::size_t given = 0;
    for(const std::string_view field : at.fields)
        given += field.size();
    for(const auto &[path, value] : seen.values)
        if(value.size() > given + byte_ceiling)
            return "'" + path + "' has " + std::to_string(value.size()) + " bytes from an input of " + std::to_string(given) + " and a ceiling of " + std::to_string(byte_ceiling);
    return std::nullopt;
}

inline std::optional<std::string> outcome_violation(const token_case &at, const token_outcome &seen)
{
    if(seen.refusal)
        return refusal_violation(*seen.refusal);
    if(std::optional<std::string> leak = leak_violation(at, seen))
        return leak;
    if(std::optional<std::string> nesting = nesting_violation(at, seen))
        return nesting;
    return size_violation(at, seen);
}

inline std::optional<std::string> token_violation(std::string_view input)
{
    const token_case    at         = token_case_of(input);
    const token_outcome first_pass = outcome_in(first_pass_space(), at);
    const token_outcome tree       = outcome_in(tree_space(), at);
    if(std::optional<std::string> violation = outcome_violation(at, first_pass))
        return violation;
    if(std::optional<std::string> violation = outcome_violation(at, tree))
        return violation;
    return differential_violation(at, first_pass, tree);
}

}

#endif
