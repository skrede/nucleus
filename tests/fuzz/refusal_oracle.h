#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_REFUSAL_ORACLE_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_REFUSAL_ORACLE_H

#include <string>
#include <optional>
#include <string_view>

namespace nucleus::fuzz {

// A load puts the label of the source before the reason, so a reason that is missing leaves the colon at the end.
inline std::optional<std::string> refusal_violation(std::string_view message)
{
    if(message.empty() || message.ends_with(": "))
        return "a refusal carries no reason";
    return std::nullopt;
}

}

#endif
