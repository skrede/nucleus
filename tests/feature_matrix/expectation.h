#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_EXPECTATION_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_EXPECTATION_H

#include "feature_matrix/verdict.h"

#include <array>
#include <string_view>

namespace nucleus::feature_matrix {

// Texts that a reason always contains. A place left empty matches every reason.
using reason_fragments = std::array<std::string_view, 3>;

struct expectation
{
    outcome          result;
    reason_fragments fragments;
};

inline constexpr expectation no_failure{outcome::holds, {}};

}

#endif
