#include "feature_matrix/typo_rejection/typo_rejection.h"
#include "feature_matrix/typo_rejection/known_failing_cells.h"

#include "feature_matrix/axes.h"
#include "feature_matrix/run_set.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/mechanism.h"
#include "feature_matrix/verdict_check.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <vector>
#include <cstddef>

using namespace nucleus::feature_matrix;

TEST_CASE("the typo rules list the expected cells", "[feature_matrix][typo_rejection]")
{
    const cell_split cells = split_by(schema_shape_cells(), known_failing_typo_rejection);
    CHECK(cells.unlisted.size() == 21);
    CHECK(cells_per_mechanism(typo_rejection_mechanisms, cells.listed) == std::vector<std::size_t>{12, 21});
}

TEST_CASE("an undeclared segment at any depth of a path is refused", "[feature_matrix][typo_rejection]")
{
    const cell_split cells = split_by(schema_shape_cells(), known_failing_typo_rejection);
    const cell       at    = GENERATE_REF(from_range(cells.unlisted));
    check_verdict(at, refuses_undeclared_segments(at), no_failure);
}

TEST_CASE("each cell listed as accepting an undeclared segment still fails the same way", "[feature_matrix][typo_rejection]")
{
    const cell_split cells = split_by(schema_shape_cells(), known_failing_typo_rejection);
    const cell       at    = GENERATE_REF(from_range(cells.listed));
    check_verdict(at, refuses_undeclared_segments(at), expected_verdict(typo_rejection_mechanisms, at));
}
