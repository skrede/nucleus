#include "feature_matrix/scope_freeze/scope_freeze.h"
#include "feature_matrix/scope_freeze/known_failing_cells.h"

#include "feature_matrix/axes.h"
#include "feature_matrix/run_set.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/cell_load.h"
#include "feature_matrix/cell_text.h"
#include "feature_matrix/schema_factory.h"
#include "feature_matrix/document_factory.h"

#include "feature_matrix/conservation/known_failing_cells.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <set>
#include <string>
#include <vector>

using namespace nucleus::feature_matrix;

namespace {

void check_cell(const cell &at, outcome expected)
{
    CAPTURE(at);
    const verdict seen = obeys_the_scope_policy(at);
    INFO(seen.reason);
    CHECK(seen.result == expected);
}

std::vector<cell> strained_cells(const std::vector<cell> &cells)
{
    return split_by(cells, strained).listed;
}

}

TEST_CASE("a strain takes nothing its scope policy excludes", "[feature_matrix][scope_freeze]")
{
    const cell_split cells = split_by(strained_cells(artifact_free_cells()), known_failing_scope_freeze);
    REQUIRE(cells.unlisted.size() == 18);
    REQUIRE(cells.listed.size() + cells.unlisted.size() == 192);
    const cell at = GENERATE_REF(from_range(cells.unlisted));
    check_cell(at, outcome::holds);
}

TEST_CASE("each cell listed as ignoring its scope policy still fails the same way", "[feature_matrix][scope_freeze]")
{
    const cell_split cells = split_by(strained_cells(artifact_free_cells()), known_failing_scope_freeze);
    REQUIRE(cells.listed.size() == 174);
    const cell at = GENERATE_REF(from_range(cells.listed));
    check_cell(at, expected_scope_freeze_failure(at));
}

TEST_CASE("the second document fills the scope each policy closes to it", "[feature_matrix][scope_freeze]")
{
    const std::vector<cell> cells = split_by(strained_cells(artifact_free_cells()), identity_group_at_the_root).unlisted;
    const cell              at    = GENERATE_REF(from_range(cells));
    CAPTURE(at);
    const nucleus::expected<nucleus::config_space, nucleus::error> space = space_of(at);
    REQUIRE(space);
    const nucleus::load_result loaded = load_second_document_alone(at, *space);
    REQUIRE(loaded);
    const std::set<std::string> keys = intruding_keys(at, *loaded);
    CHECK(keys.contains("cluster/server/limit"));
    const std::string route_id = route_path(at, 0) + "/id";
    CHECK(keys.contains(route_id) == closed_to_the_second_document(at, route_id));
}

TEST_CASE("the scope rules agree with every legal strained cell", "[feature_matrix][scope_freeze][.exhaustive]")
{
    const std::vector<cell> cells = strained_cells(legal_cells());
    const cell              at    = GENERATE_REF(from_range(cells));
    check_cell(at, known_failing_scope_freeze(at) ? expected_scope_freeze_failure(at) : outcome::holds);
}
