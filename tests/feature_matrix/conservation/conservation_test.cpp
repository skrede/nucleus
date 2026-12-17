#include "feature_matrix/conservation/conservation.h"
#include "feature_matrix/conservation/known_failing_cells.h"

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

TEST_CASE("the conservation rules list the expected cells", "[feature_matrix][conservation]")
{
    const cell_split cells = split_by(artifact_free_cells(), known_failing_conservation);
    CHECK(cells.unlisted.size() == 167);
    CHECK(cells_per_mechanism(conservation_mechanisms, cells.listed) == std::vector<std::size_t>{92, 19, 12, 16, 44});
}

TEST_CASE("every value a single layer supplies is stored", "[feature_matrix][conservation]")
{
    const cell_split cells = split_by(artifact_free_cells(), known_failing_conservation);
    const cell       at    = GENERATE_REF(from_range(cells.unlisted));
    check_verdict(at, conserves_values(at), no_failure);
}

TEST_CASE("each cell listed as losing a layer's values still fails the same way", "[feature_matrix][conservation]")
{
    const cell_split cells = split_by(artifact_free_cells(), known_failing_conservation);
    const cell       at    = GENERATE_REF(from_range(cells.listed));
    check_verdict(at, conserves_values(at), expected_verdict(conservation_mechanisms, at));
}

TEST_CASE("the conservation rules agree with every legal cell", "[feature_matrix][conservation][.exhaustive]")
{
    const cell at = GENERATE_REF(from_range(legal_cells()));
    check_verdict(at, conserves_values(at), expected_verdict(conservation_mechanisms, at));
}
