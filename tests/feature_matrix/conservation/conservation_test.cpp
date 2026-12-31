#include "feature_matrix/conservation/conservation.h"

#include "feature_matrix/axes.h"
#include "feature_matrix/run_set.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/expectation.h"
#include "feature_matrix/verdict_check.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_range.hpp>

using namespace nucleus::feature_matrix;

TEST_CASE("every value a single layer supplies is stored", "[feature_matrix][conservation]")
{
    const cell at = GENERATE_REF(from_range(artifact_free_cells()));
    check_verdict(at, conserves_values(at), no_failure);
}

TEST_CASE("every legal cell stores every value a single layer supplies", "[feature_matrix][conservation][.exhaustive]")
{
    const cell at = GENERATE_REF(from_range(legal_cells()));
    check_verdict(at, conserves_values(at), no_failure);
}
