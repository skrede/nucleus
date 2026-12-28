#ifndef HPP_GUARD_NUCLEUS_TOKENIZER_BUILTIN_OUTPUT_SIZE_H
#define HPP_GUARD_NUCLEUS_TOKENIZER_BUILTIN_OUTPUT_SIZE_H

#include "nucleus/tokenizer/named_args.h"
#include "nucleus/tokenizer/substring_search.h"

#include <span>
#include <string>
#include <cstddef>
#include <cstdint>
#include <algorithm>
#include <string_view>

namespace nucleus {

inline const token_argument *find_argument(std::span<const token_argument> args, std::string_view name, bool is_list)
{
    const auto found = std::ranges::find(args, name, &token_argument::name);
    if(found == args.end() || found->is_list != is_list || (!is_list && found->values.empty()))
        return nullptr;
    return &*found;
}

inline std::uint64_t replace_output_size(std::span<const token_argument> args)
{
    const token_argument *value = find_argument(args, "value", false);
    const token_argument *from  = find_argument(args, "from", false);
    const token_argument *to    = find_argument(args, "to", false);
    if(args.size() != 3 || value == nullptr || from == nullptr || to == nullptr)
        return 0;
    const std::string_view text   = value->values.front();
    const std::string_view needle = from->values.front();
    std::uint64_t          found  = 0;
    for_each_occurrence(text, needle, [&found](std::size_t)
                        { ++found; });
    return text.size() - (found * needle.size()) + (found * to->values.front().size());
}

inline std::uint64_t concat_output_size(std::span<const token_argument> args)
{
    const token_argument *values    = find_argument(args, "values", true);
    const token_argument *separator = find_argument(args, "separator", false);
    if(args.size() != (separator == nullptr ? 1 : 2) || values == nullptr || values->values.empty())
        return 0;
    std::uint64_t size = separator == nullptr ? 0 : separator->values.front().size();
    size *= values->values.size() - 1;
    for(const std::string &element : values->values)
        size += element.size();
    return size;
}

// What a function of the engine's own `string` tokenizer will return, for those whose output can be far larger than their
// arguments. 0 for every other one, and for arguments that the call itself refuses, so that its error is the one reported.
inline std::uint64_t builtin_output_size(std::string_view name, std::span<const token_argument> args)
{
    if(name == "replace")
        return replace_output_size(args);
    return name == "concat" ? concat_output_size(args) : 0;
}

}

#endif
