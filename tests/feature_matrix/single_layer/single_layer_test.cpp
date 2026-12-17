#include "feature_matrix/single_layer/single_layer.h"
#include "feature_matrix/single_layer/known_failing_cells.h"

#include "feature_matrix/axes.h"
#include "feature_matrix/run_set.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/cell_text.h"
#include "feature_matrix/mechanism.h"
#include "feature_matrix/verdict_check.h"
#include "feature_matrix/schema_factory.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <vector>
#include <cstddef>

using namespace nucleus::feature_matrix;

namespace {

std::vector<cell> judged(const std::vector<cell> &cells)
{
    return split_by(cells, writes_only_the_nested_keyed_collection).unlisted;
}

}

TEST_CASE("the single-layer rules list the expected cells", "[feature_matrix][single_layer]")
{
    const cell_split cells = split_by(judged(artifact_free_cells()), known_failing_single_layer);
    CHECK(artifact_free_cells().size() - cells.listed.size() - cells.unlisted.size() == 39);
    CHECK(cells.unlisted.size() == 67);
    CHECK(cells_per_mechanism(single_layer_mechanisms, cells.listed) == std::vector<std::size_t>{68, 19, 12, 8, 8, 6, 13, 2});
}

TEST_CASE("every instance comes from one layer", "[feature_matrix][single_layer]")
{
    const cell_split cells = split_by(judged(artifact_free_cells()), known_failing_single_layer);
    const cell       at    = GENERATE_REF(from_range(cells.unlisted));
    check_verdict(at, takes_each_instance_from_one_layer(at), holds());
}

TEST_CASE("each cell listed as mixing layers still fails the same way", "[feature_matrix][single_layer]")
{
    const cell_split cells = split_by(judged(artifact_free_cells()), known_failing_single_layer);
    const cell       at    = GENERATE_REF(from_range(cells.listed));
    check_verdict(at, takes_each_instance_from_one_layer(at), expected_verdict(single_layer_mechanisms, at));
}

TEST_CASE("a layer that writes only a nested keyed collection builds its schema and gets no verdict", "[feature_matrix][single_layer]")
{
    const std::vector<cell> cells = split_by(artifact_free_cells(), writes_only_the_nested_keyed_collection).listed;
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
