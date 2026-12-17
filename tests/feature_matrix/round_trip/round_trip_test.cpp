#include "feature_matrix/round_trip/round_trip.h"
#include "feature_matrix/round_trip/known_failing_cells.h"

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

TEST_CASE("the round-trip rules list the expected cells", "[feature_matrix][round_trip]")
{
    const cell_split cells = split_by(run_set(), known_failing_round_trip);
    CHECK(cells.unlisted.size() == 250);
    CHECK(cells_per_mechanism(round_trip_mechanisms, cells.listed) == std::vector<std::size_t>{228, 55, 36, 64, 48, 44, 3, 72});
}

TEST_CASE("what an emitter writes reloads to the same keys and values", "[feature_matrix][round_trip]")
{
    const cell_split cells = split_by(run_set(), known_failing_round_trip);
    const cell       at    = GENERATE_REF(from_range(cells.unlisted));
    check_verdict(at, survives_the_round_trip(at), no_failure);
}

TEST_CASE("each cell listed as lost on the round trip still fails the same way", "[feature_matrix][round_trip]")
{
    const cell_split cells = split_by(run_set(), known_failing_round_trip);
    const cell       at    = GENERATE_REF(from_range(cells.listed));
    check_verdict(at, survives_the_round_trip(at), expected_verdict(round_trip_mechanisms, at));
}

TEST_CASE("the round-trip rules agree with every legal cell", "[feature_matrix][round_trip][.exhaustive]")
{
    const cell at = GENERATE_REF(from_range(legal_cells()));
    check_verdict(at, survives_the_round_trip(at), expected_verdict(round_trip_mechanisms, at));
}
