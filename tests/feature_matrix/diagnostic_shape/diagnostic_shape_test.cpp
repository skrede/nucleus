#include "feature_matrix/diagnostic_shape/diagnostic_shape.h"

#include "feature_matrix/axes.h"
#include "feature_matrix/run_set.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/expectation.h"
#include "feature_matrix/verdict_check.h"

#include "nucleus/utility/display_controls.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <string>
#include <vector>

using namespace nucleus::feature_matrix;

TEST_CASE("the diagnostic-shape rule covers every schema shape", "[feature_matrix][diagnostic_shape]")
{
    CHECK(schema_shape_cells().size() == 54);
}

TEST_CASE("a refused printable value is one line of the diagnostic", "[feature_matrix][diagnostic_shape]")
{
    const std::vector<cell> cells = schema_shape_cells();
    const cell              at    = GENERATE_REF(from_range(cells));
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

TEST_CASE("a refused value cannot add a line or a control to the diagnostic", "[feature_matrix][diagnostic_shape]")
{
    const std::vector<cell> cells = schema_shape_cells();
    const cell              at    = GENERATE_REF(from_range(cells));
    check_verdict(at, reports_a_level_on_one_line(at, forging_level), no_failure);
}
