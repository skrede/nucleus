#include "feature_matrix/single_layer/single_layer.h"
#include "feature_matrix/single_layer/known_failing_cells.h"

#include "feature_matrix/axes.h"
#include "feature_matrix/run_set.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/cell_text.h"
#include "feature_matrix/schema_factory.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <vector>

using namespace nucleus::feature_matrix;

namespace {

void check_cell(const cell &at, outcome expected)
{
    CAPTURE(at);
    const verdict seen = takes_each_instance_from_one_layer(at);
    INFO(seen.reason);
    CHECK(seen.result == expected);
}

std::vector<cell> judged(const std::vector<cell> &cells)
{
    return split_by(cells, writes_only_the_nested_keyed_collection).unlisted;
}

}

TEST_CASE("every instance comes from one layer", "[feature_matrix][single_layer]")
{
    const cell_split cells = split_by(judged(artifact_free_cells()), known_failing_single_layer);
    REQUIRE(cells.unlisted.size() == 64);
    REQUIRE(cells.listed.size() + cells.unlisted.size() + 39 == artifact_free_cells().size());
    const cell at = GENERATE_REF(from_range(cells.unlisted));
    check_cell(at, outcome::holds);
}

TEST_CASE("each cell listed as mixing layers still fails the same way", "[feature_matrix][single_layer]")
{
    const cell_split cells = split_by(judged(artifact_free_cells()), known_failing_single_layer);
    REQUIRE(cells.listed.size() == 136);
    const cell at = GENERATE_REF(from_range(cells.listed));
    check_cell(at, expected_single_layer_failure(at));
}

TEST_CASE("a layer that writes only a nested keyed collection is loaded without a verdict", "[feature_matrix][single_layer]")
{
    const std::vector<cell> cells = split_by(artifact_free_cells(), writes_only_the_nested_keyed_collection).listed;
    REQUIRE(cells.size() == 39);
    const cell at = GENERATE_REF(from_range(cells));
    CAPTURE(at);
    CHECK(takes_each_instance_from_one_layer(at).result != outcome::refused_schema);
}

TEST_CASE("the single-layer rules agree with every legal cell", "[feature_matrix][single_layer][.exhaustive]")
{
    const std::vector<cell> cells = judged(legal_cells());
    const cell              at    = GENERATE_REF(from_range(cells));
    check_cell(at, known_failing_single_layer(at) ? expected_single_layer_failure(at) : outcome::holds);
}
