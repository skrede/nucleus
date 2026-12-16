#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_VERDICT_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_VERDICT_H

#include "nucleus/error.h"

#include <string>
#include <cstdint>
#include <ostream>
#include <utility>
#include <string_view>

namespace nucleus::feature_matrix {

enum class outcome : std::uint8_t
{
    holds,
    violated,
    refused_schema,
    refused_load,
    refused_emit,
    refused_reload,
};

struct verdict
{
    outcome     result;
    std::string reason;
};

inline verdict holds()
{
    return {outcome::holds, {}};
}

inline verdict violated(std::string reason)
{
    return {outcome::violated, std::move(reason)};
}

inline verdict refused(outcome stage, const error &cause)
{
    return {stage, std::string(nucleus::to_string(cause.code)) + ": " + cause.message};
}

inline std::string_view to_string(outcome result)
{
    switch(result)
    {
        case outcome::holds:          return "holds";
        case outcome::violated:       return "violated";
        case outcome::refused_schema: return "refused_schema";
        case outcome::refused_load:   return "refused_load";
        case outcome::refused_emit:   return "refused_emit";
        case outcome::refused_reload: return "refused_reload";
    }
    return "unknown";
}

inline std::ostream &operator<<(std::ostream &out, outcome result)
{
    return out << to_string(result);
}

}

#endif
