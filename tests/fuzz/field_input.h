#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_FIELD_INPUT_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_FIELD_INPUT_H

#include <vector>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace nucleus::fuzz {

struct field_input
{
    std::vector<std::string_view> fields;
    std::uint8_t                  options;
};

inline std::vector<std::string_view> nul_separated(std::string_view text)
{
    std::vector<std::string_view> fields;
    for(std::size_t end = text.find('\0'); end != std::string_view::npos; end = text.find('\0'))
    {
        fields.push_back(text.substr(0, end));
        text.remove_prefix(end + 1);
    }
    fields.push_back(text);
    return fields;
}

// The first byte holds the options of the target, the rest is NUL-separated fields. Every input is accepted and yields
// at least one field, so a fuzzer never spends a run on an input the format refuses.
inline field_input split_fields(std::string_view input)
{
    if(input.empty())
        return field_input{nul_separated(input), 0};
    return field_input{nul_separated(input.substr(1)), static_cast<std::uint8_t>(input.front())};
}

}

#endif
