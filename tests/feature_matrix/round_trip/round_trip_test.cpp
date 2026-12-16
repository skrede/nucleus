#include "feature_matrix/round_trip/round_trip.h"
#include "feature_matrix/round_trip/known_failing_cells.h"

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
    const verdict seen = survives_the_round_trip(at);
    INFO(seen.reason);
    CHECK(seen.result == expected);
}

}

TEST_CASE("what an emitter writes reloads to the same keys and values", "[feature_matrix][round_trip]")
{
    const cell_split cells = split_by(run_set(), known_failing_round_trip);
    REQUIRE(cells.unlisted.size() == 174);
    REQUIRE(cells.listed.size() + cells.unlisted.size() == 681);
    const cell at = GENERATE_REF(from_range(cells.unlisted));
    check_cell(at, outcome::holds);
}

TEST_CASE("each cell listed as lost on the round trip still fails at the same stage", "[feature_matrix][round_trip]")
{
    const cell_split cells = split_by(run_set(), known_failing_round_trip);
    REQUIRE(cells.listed.size() == 507);
    REQUIRE(cells.listed.size() + cells.unlisted.size() == 681);
    const cell at = GENERATE_REF(from_range(cells.listed));
    check_cell(at, expected_round_trip_failure(at));
}

TEST_CASE("the round-trip rules agree with every legal cell", "[feature_matrix][round_trip][.exhaustive]")
{
    const cell at = GENERATE_REF(from_range(legal_cells()));
    check_cell(at, known_failing_round_trip(at) ? expected_round_trip_failure(at) : outcome::holds);
}
