#include "feature_matrix/typo_rejection/typo_rejection.h"

#include "feature_matrix/axes.h"
#include "feature_matrix/run_set.h"
#include "feature_matrix/expectation.h"
#include "feature_matrix/verdict_check.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <vector>

using namespace nucleus::feature_matrix;

TEST_CASE("the typo rule covers every schema shape", "[feature_matrix][typo_rejection]")
{
    CHECK(schema_shape_cells().size() == 54);
}

TEST_CASE("an undeclared segment at any depth of a path is refused", "[feature_matrix][typo_rejection]")
{
    const std::vector<cell> cells = schema_shape_cells();
    const cell              at    = GENERATE_REF(from_range(cells));
    check_verdict(at, refuses_undeclared_segments(at), no_failure);
}
