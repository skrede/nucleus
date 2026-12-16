#include "feature_matrix/conservation/conservation.h"
#include "feature_matrix/conservation/known_failing_cells.h"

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
    const verdict seen = conserves_values(at);
    INFO(seen.reason);
    CHECK(seen.result == expected);
}

}

TEST_CASE("every value a single layer supplies is stored", "[feature_matrix][conservation]")
{
    const cell_split cells = split_by(artifact_free_cells(), known_failing_conservation);
    REQUIRE(cells.unlisted.size() == 80);
    REQUIRE(cells.listed.size() + cells.unlisted.size() == 239);
    const cell at = GENERATE_REF(from_range(cells.unlisted));
    check_cell(at, outcome::holds);
}

TEST_CASE("each cell listed as losing a layer's values still fails the same way", "[feature_matrix][conservation]")
{
    const cell_split cells = split_by(artifact_free_cells(), known_failing_conservation);
    REQUIRE(cells.listed.size() == 159);
    REQUIRE(cells.listed.size() + cells.unlisted.size() == 239);
    const cell at = GENERATE_REF(from_range(cells.listed));
    check_cell(at, expected_conservation_failure(at));
}

TEST_CASE("the conservation rules agree with every legal cell", "[feature_matrix][conservation][.exhaustive]")
{
    const cell at = GENERATE_REF(from_range(legal_cells()));
    check_cell(at, known_failing_conservation(at) ? expected_conservation_failure(at) : outcome::holds);
}
