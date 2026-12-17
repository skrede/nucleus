#include "feature_matrix/single_layer/single_layer.h"
#include "feature_matrix/single_layer/unjudged_cells.h"
#include "feature_matrix/single_layer/known_failing_cells.h"

#include "feature_matrix/axes.h"
#include "feature_matrix/run_set.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/cell_text.h"
#include "feature_matrix/mechanism.h"
#include "feature_matrix/verdict_check.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <vector>
#include <cstddef>
#include <algorithm>

using namespace nucleus::feature_matrix;

namespace {

std::vector<cell> judged(const std::vector<cell> &cells)
{
    return split_by(cells, gets_no_verdict).unlisted;
}

}

TEST_CASE("the single-layer rules list the expected cells", "[feature_matrix][single_layer]")
{
    const cell_split cells = split_by(judged(artifact_free_cells()), known_failing_single_layer);
    CHECK(cells.unlisted.size() == 46);
    CHECK(cells_per_mechanism(single_layer_mechanisms, cells.listed) == std::vector<std::size_t>{68, 19, 12, 2, 2, 4, 4, 13, 2});
}

TEST_CASE("each reason for withholding a verdict covers the expected cells", "[feature_matrix][single_layer]")
{
    const std::vector<cell> cells = split_by(artifact_free_cells(), gets_no_verdict).listed;
    CHECK(cells.size() == 70);
    CHECK(std::ranges::count_if(cells, writes_only_the_nested_keyed_collection) == 39);
    CHECK(std::ranges::count_if(cells, writes_a_keyed_collection_into_the_selected_strain) == 25);
    CHECK(std::ranges::count_if(cells, supplies_a_keyed_collection_through_an_anonymous_server) == 6);
}

TEST_CASE("every instance comes from one layer", "[feature_matrix][single_layer]")
{
    const cell_split cells = split_by(judged(artifact_free_cells()), known_failing_single_layer);
    const cell       at    = GENERATE_REF(from_range(cells.unlisted));
    check_verdict(at, takes_each_instance_from_one_layer(at), no_failure);
}

TEST_CASE("each cell listed as mixing layers still fails the same way", "[feature_matrix][single_layer]")
{
    const cell_split cells = split_by(judged(artifact_free_cells()), known_failing_single_layer);
    const cell       at    = GENERATE_REF(from_range(cells.listed));
    check_verdict(at, takes_each_instance_from_one_layer(at), expected_verdict(single_layer_mechanisms, at));
}

TEST_CASE("a cell without a verdict builds its schema", "[feature_matrix][single_layer]")
{
    const std::vector<cell> cells = split_by(artifact_free_cells(), gets_no_verdict).listed;
    const cell              at    = GENERATE_REF(from_range(cells));
    CAPTURE(at);
    CHECK(takes_each_instance_from_one_layer(at).result != outcome::refused_schema);
}

TEST_CASE("the single-layer rules agree with every legal cell", "[feature_matrix][single_layer][.exhaustive]")
{
    const std::vector<cell> cells = judged(legal_cells());
    const cell              at    = GENERATE_REF(from_range(cells));
    check_verdict(at, takes_each_instance_from_one_layer(at), expected_verdict(single_layer_mechanisms, at));
}
