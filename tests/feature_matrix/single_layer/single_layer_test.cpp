#include "feature_matrix/single_layer/single_layer.h"

#include "feature_matrix/axes.h"
#include "feature_matrix/run_set.h"
#include "feature_matrix/expectation.h"
#include "feature_matrix/verdict_check.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include <vector>

using namespace nucleus::feature_matrix;

TEST_CASE("the single-layer rule judges the expected cells", "[feature_matrix][single_layer]")
{
    CHECK(artifact_free_cells().size() == 350);
}

TEST_CASE("every instance comes from one layer", "[feature_matrix][single_layer]")
{
    const std::vector<cell> cells = artifact_free_cells();
    const cell              at    = GENERATE_REF(from_range(cells));
    check_verdict(at, takes_each_instance_from_one_layer(at), no_failure);
}

TEST_CASE("the single-layer rule holds in every legal cell", "[feature_matrix][single_layer][.exhaustive]")
{
    const std::vector<cell> cells = legal_cells();
    const cell              at    = GENERATE_REF(from_range(cells));
    check_verdict(at, takes_each_instance_from_one_layer(at), no_failure);
}
