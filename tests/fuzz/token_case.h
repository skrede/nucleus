#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_TOKEN_CASE_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_TOKEN_CASE_H

#include "fuzz/field_input.h"

#include "nucleus/config.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/tokenizer/tokenizer.h"
#include "nucleus/tokenizer/resolve_error.h"
#include "nucleus/tokenizer/tree_tokenizer.h"
#include "nucleus/tokenizer/tokenizer_builder.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/utility/escaped_text.h"

#include "nucleus/config_source/source_stack.h"

#include <map>
#include <array>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <utility>
#include <optional>
#include <algorithm>
#include <string_view>

namespace nucleus::fuzz {

// The defaults admit 64 MiB per load, too much for the memory limit of a fuzz run.
inline constexpr std::size_t substitution_ceiling = 64;
inline constexpr std::size_t byte_ceiling         = 4096;

inline constexpr std::array<std::string_view, 3> field_paths{"a/v", "a/b", "a/sel"};

struct token_case
{
    std::vector<std::string_view> fields;
    bool                          echoes;
};

struct token_outcome
{
    std::map<std::string, std::string> values;
    std::optional<std::string>         refusal;
};

// The digit '0' names the case whose resolver gives hexadecimal digits, '1' the one whose resolver gives the second field,
// so a corpus file can be written by hand.
inline token_case token_case_of(std::string_view input)
{
    field_input split = split_fields(input);
    split.fields.resize(std::min(split.fields.size(), field_paths.size()));
    return token_case{std::move(split.fields), (split.options & 1U) != 0};
}

inline std::string hexadecimal(std::string_view text)
{
    constexpr std::string_view digits = "0123456789abcdef";
    std::string                form;
    for(const char c : text)
    {
        const auto byte = static_cast<std::uint8_t>(c);
        form += digits[byte >> 4U];
        form += digits[byte & 15U];
    }
    return form;
}

// The spaces are built once, so their resolver finds here what it gives for the input at hand.
inline std::optional<std::string> &echoed_text()
{
    static std::optional<std::string> text;
    return text;
}

inline token_result host_text(std::string_view field)
{
    if(field.starts_with('n'))
        return unexpected(resolve_error(resolve_errc::missing_field, "the host has no such field"));
    return echoed_text() ? *echoed_text() : hexadecimal(field);
}

// Aborts instead of reporting, since a fuzz target links no test framework.
inline config_space built_or_abort(config_space_builder &builder, const registration_result &installed)
{
    if(!installed)
        std::abort();
    auto space = std::move(builder).build();
    if(!space)
        std::abort();
    return std::move(space).value();
}

inline const config_space &first_pass_space()
{
    static const config_space space = []
    {
        tokenizer_builder host("host");
        host.set_wildcard(host_text);
        config_space_builder builder;
        const auto           installed = builder.install_tokenizer(std::move(host).build());
        return built_or_abort(builder, installed);
    }();
    return space;
}

inline const config_space &tree_space()
{
    static const config_space space = []
    {
        config_space_builder builder;
        const auto           installed = builder.install_tree_tokenizer(tree_tokenizer("host", [](const tree_access &access)
                                                                                       { return host_text(access.field_name); }));
        return built_or_abort(builder, installed);
    }();
    return space;
}

inline token_outcome outcome_in(const config_space &space, const token_case &at)
{
    echoed_text() = at.echoes ? std::optional<std::string>(at.fields.size() > 1 ? at.fields[1] : "") : std::nullopt;
    std::vector<std::pair<std::string, std::string>> entries;
    for(std::size_t i = 0; i < at.fields.size(); ++i)
        entries.emplace_back(field_paths[i], at.fields[i]);
    load_options options;
    options.expansion_budget      = substitution_ceiling;
    options.expansion_byte_budget = byte_ceiling;
    const load_result loaded      = load_config(space, source_stack{runtime_source(std::move(entries))}, options);
    if(!loaded)
        return token_outcome{{}, loaded.error().message};
    token_outcome seen;
    for(const std::string &path : loaded->keys())
        seen.values.emplace(path, loaded->get(path).value_or(""));
    return seen;
}

inline std::string shown(const token_outcome &seen)
{
    if(seen.refusal)
        return "refused: " + escaped_text(*seen.refusal);
    std::string text = "loaded:";
    for(const auto &[path, value] : seen.values)
        text += " " + path + "='" + escaped_text(value) + "'";
    return text;
}

}

#endif
