#include "feature_matrix/typo_rejection/typo_rejection.h"
#include "feature_matrix/typo_rejection/known_failing_cells.h"

#include "feature_matrix/axes.h"
#include "feature_matrix/run_set.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/cell_text.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_range.hpp>

using namespace nucleus::feature_matrix;

namespace {

void check_cell(const cell &at, outcome expected)
{
    CAPTURE(at);
    const verdict seen = refuses_undeclared_segments(at);
    INFO(seen.reason);
    CHECK(seen.result == expected);
}

}

TEST_CASE("an undeclared segment at any depth of a path is refused", "[feature_matrix][typo_rejection]")
{
    const cell_split cells = split_by(schema_shape_cells(), known_failing_typo_rejection);
    REQUIRE(cells.unlisted.size() == 21);
    REQUIRE(cells.listed.size() + cells.unlisted.size() == 54);
    const cell at = GENERATE_REF(from_range(cells.unlisted));
    check_cell(at, outcome::holds);
}

TEST_CASE("each cell listed as accepting an undeclared segment still fails the same way", "[feature_matrix][typo_rejection]")
{
    const cell_split cells = split_by(schema_shape_cells(), known_failing_typo_rejection);
    REQUIRE(cells.listed.size() == 33);
    REQUIRE(cells.listed.size() + cells.unlisted.size() == 54);
    const cell at = GENERATE_REF(from_range(cells.listed));
    check_cell(at, expected_typo_rejection_failure(at));
}
