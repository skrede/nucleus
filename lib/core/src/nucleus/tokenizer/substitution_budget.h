#ifndef HPP_GUARD_NUCLEUS_TOKENIZER_SUBSTITUTION_BUDGET_H
#define HPP_GUARD_NUCLEUS_TOKENIZER_SUBSTITUTION_BUDGET_H

#include "nucleus/tokenizer/tokenizer.h"
#include "nucleus/tokenizer/resolve_error.h"

#include "nucleus/format.h"
#include "nucleus/expected.h"

#include <cstddef>
#include <cstdint>
#include <utility>

namespace nucleus {

// Default ceilings on what the substitutions of one load, spanning both token passes, may number and produce.
// The first stops billion-laughs amplification, the second a few large values spliced many times.
inline constexpr std::size_t default_expansion_budget      = 10000;
inline constexpr std::size_t default_expansion_byte_budget = 67108864;

// Borrowed by reference so every value in a load shares one budget: the ceilings are per-load, not per-value and not
// per-pass. They bound the fanout that a depth cap alone cannot stop.
struct substitution_budget
{
    std::size_t count;
    std::size_t cap;
    std::size_t bytes;
    std::size_t byte_cap;

    substitution_budget(std::size_t most_substitutions, std::size_t most_bytes)
            : count(0)
            , cap(most_substitutions)
            , bytes(0)
            , byte_cap(most_bytes)
    {
    }

    substitution_budget unspent() const { return {cap, byte_cap}; }

    expected<void, resolve_error> charge()
    {
        ++count;
        if(count > cap)
            return unexpected(resolve_error(resolve_errc::budget_exceeded,
                                            nucleus::format("substitution budget ({}) exceeded", cap)));
        return {};
    }

    // 64 bits on every target, because a size computed ahead of the output can be more than a std::size_t holds.
    expected<void, resolve_error> admits(std::uint64_t size) const
    {
        if(size > byte_cap - bytes)
            return unexpected(resolve_error(resolve_errc::budget_exceeded,
                                            nucleus::format("expansion byte budget ({}) exceeded", byte_cap)));
        return {};
    }

    expected<void, resolve_error> charge_bytes(std::size_t size)
    {
        if(auto admitted = admits(size); !admitted)
            return admitted;
        bytes += size;
        return {};
    }

    token_result charged(token_result produced)
    {
        if(!produced)
            return produced;
        if(auto counted = charge_bytes(produced.value().size()); !counted)
            return unexpected(std::move(counted).error());
        return produced;
    }
};

}

#endif
