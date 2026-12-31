#include "feature_matrix/round_trip/round_trip.h"
#include "feature_matrix/round_trip/anchored_round_trip.h"

#include "feature_matrix/axes.h"
#include "feature_matrix/run_set.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/expectation.h"
#include "feature_matrix/verdict_check.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_range.hpp>

using namespace nucleus::feature_matrix;

TEST_CASE("what an emitter writes reloads to the same keys and values", "[feature_matrix][round_trip]")
{
    const cell at = GENERATE_REF(from_range(run_set()));
    check_verdict(at, survives_the_round_trip(at), no_failure);
}

TEST_CASE("what an emitter writes for a legal cell reloads to the same keys and values", "[feature_matrix][round_trip][.exhaustive]")
{
    const cell at = GENERATE_REF(from_range(legal_cells()));
    check_verdict(at, survives_the_round_trip(at), no_failure);
}

TEST_CASE("flags beneath every anchor of a cell reload to the same keys and values", "[feature_matrix][round_trip][anchor]")
{
    const cell at = GENERATE_REF(from_range(argv_cells(run_set())));
    check_verdict(at, survives_beneath_every_anchor(at), no_failure);
}

TEST_CASE("flags beneath every anchor of a legal cell reload to the same keys and values", "[feature_matrix][round_trip][anchor][.exhaustive]")
{
    const cell at = GENERATE_REF(from_range(argv_cells(legal_cells())));
    check_verdict(at, survives_beneath_every_anchor(at), no_failure);
}
