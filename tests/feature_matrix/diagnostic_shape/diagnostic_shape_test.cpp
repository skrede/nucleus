#include "feature_matrix/diagnostic_shape/diagnostic_shape.h"
#include "feature_matrix/diagnostic_shape/known_failing_cells.h"

#include "feature_matrix/axes.h"
#include "feature_matrix/run_set.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/mechanism.h"
#include "feature_matrix/verdict_check.h"

#include "feature_matrix/conservation/known_failing_cells.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <vector>
#include <cstddef>

using namespace nucleus::feature_matrix;

TEST_CASE("the diagnostic-shape rules list the expected cells", "[feature_matrix][diagnostic_shape]")
{
    const cell_split cells = split_by(schema_shape_cells(), known_failing_diagnostic_shape);
    CHECK(cells.unlisted.empty());
    CHECK(cells_per_mechanism(diagnostic_shape_mechanisms, cells.listed) == std::vector<std::size_t>{12, 42});
}

TEST_CASE("a refused printable value is one line of the diagnostic", "[feature_matrix][diagnostic_shape]")
{
    const cell_split cells = split_by(schema_shape_cells(), identity_group_at_the_root.reaches);
    const cell       at    = GENERATE_REF(from_range(cells.unlisted));
    check_verdict(at, reports_a_level_on_one_line(at, "wrong"), holds());
}

TEST_CASE("each cell listed as letting a value forge a reason still fails the same way", "[feature_matrix][diagnostic_shape]")
{
    const cell_split cells = split_by(schema_shape_cells(), known_failing_diagnostic_shape);
    const cell       at    = GENERATE_REF(from_range(cells.listed));
    check_verdict(at, reports_a_level_on_one_line(at, forging_level), expected_verdict(diagnostic_shape_mechanisms, at));
}
