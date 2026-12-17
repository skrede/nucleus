#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_VERDICT_CHECK_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_VERDICT_CHECK_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/cell_text.h"

#include <catch2/catch_message.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

namespace nucleus::feature_matrix {

// The stage alone would let a second defect hide behind the listed one.
inline void check_verdict(const cell &at, const verdict &seen, const verdict &expected)
{
    CAPTURE(at);
    INFO(seen.reason);
    CHECK(seen.result == expected.result);
    CHECK_THAT(seen.reason, Catch::Matchers::ContainsSubstring(expected.reason));
}

}

#endif
