#include "feature_matrix/diagnostic_shape/diagnostic_shape.h"
#include "feature_matrix/diagnostic_shape/known_failing_cells.h"

#include "feature_matrix/axes.h"
#include "feature_matrix/run_set.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/mechanism.h"
#include "feature_matrix/verdict_check.h"

#include "feature_matrix/conservation/known_failing_cells.h"

#include "nucleus/utility/display_controls.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <string>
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
    check_verdict(at, reports_a_level_on_one_line(at, "wrong"), no_failure);
}

TEST_CASE("a message that escapes a value in part or leaves it out is no clean diagnostic", "[feature_matrix][diagnostic_shape]")
{
    const std::string opening = "failed:\n  - value '";
    const std::string shown   = nucleus::detail::displayed_text(forging_level);
    const std::string c0_only = "wrong\\x1b[2J\\n  - forged\x7f\xc2\x9b\xe2\x80\xae";
    CHECK(shape_of_one_reason(opening + shown + "'", forging_level).result == outcome::holds);
    CHECK(shape_of_one_reason(opening + "'", forging_level).result == outcome::violated);
    CHECK(shape_of_one_reason(opening + c0_only + "'", forging_level).result == outcome::violated);
    for(const std::string control : {"\x7f", "\xc2\x9b", "\xe2\x80\xae"})
        CHECK(shape_of_one_reason(opening + shown + control + "'", forging_level).result == outcome::violated);
}

TEST_CASE("each cell listed as letting a value forge a reason still fails the same way", "[feature_matrix][diagnostic_shape]")
{
    const cell_split cells = split_by(schema_shape_cells(), known_failing_diagnostic_shape);
    const cell       at    = GENERATE_REF(from_range(cells.listed));
    check_verdict(at, reports_a_level_on_one_line(at, forging_level), expected_verdict(diagnostic_shape_mechanisms, at));
}
