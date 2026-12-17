#include "feature_matrix/diagnostic_shape/diagnostic_shape.h"
#include "feature_matrix/diagnostic_shape/known_failing_cells.h"

#include "feature_matrix/axes.h"
#include "feature_matrix/run_set.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/cell_text.h"

#include "feature_matrix/conservation/known_failing_cells.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <string_view>

using namespace nucleus::feature_matrix;

namespace {

void check_cell(const cell &at, std::string_view level, outcome expected)
{
    CAPTURE(at);
    const verdict seen = reports_a_level_on_one_line(at, level);
    INFO(seen.reason);
    CHECK(seen.result == expected);
}

}

TEST_CASE("a refused printable value is one line of the diagnostic", "[feature_matrix][diagnostic_shape]")
{
    const cell_split cells = split_by(schema_shape_cells(), identity_group_at_the_root);
    REQUIRE(cells.unlisted.size() == 42);
    const cell at = GENERATE_REF(from_range(cells.unlisted));
    check_cell(at, "wrong", outcome::holds);
}

TEST_CASE("each cell listed as letting a value forge a reason still fails the same way", "[feature_matrix][diagnostic_shape]")
{
    const cell_split cells = split_by(schema_shape_cells(), known_failing_diagnostic_shape);
    REQUIRE(cells.unlisted.empty());
    REQUIRE(cells.listed.size() == 54);
    const cell at = GENERATE_REF(from_range(cells.listed));
    check_cell(at, forging_level, expected_diagnostic_shape_failure(at));
}
