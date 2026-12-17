#include "feature_matrix/axes.h"
#include "feature_matrix/run_set.h"
#include "feature_matrix/pairwise.h"

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <tuple>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <algorithm>

using namespace nucleus::feature_matrix;

namespace {

using axis_pair = std::tuple<std::size_t, std::uint8_t, std::size_t, std::uint8_t>;

std::set<axis_pair> covered_pairs(const std::vector<cell> &cells)
{
    std::set<axis_pair> pairs;
    for(const cell &at : cells)
    {
        const cell_digits digits = digits_of(at);
        for(std::size_t second = 1; second < digits.size(); ++second)
            for(std::size_t first = 0; first < second; ++first)
                pairs.emplace(first, digits[first], second, digits[second]);
    }
    return pairs;
}

}

TEST_CASE("the matrix selects the expected number of cells", "[feature_matrix]")
{
    CHECK(legal_cells().size() == 1980);
    CHECK(pairwise_cells(legal_cells()).size() == 29);
    CHECK(run_set().size() == 800);
    CHECK(artifact_free_cells().size() == 350);
    CHECK(schema_shape_cells().size() == 54);
}

TEST_CASE("every selected cell is legal", "[feature_matrix]")
{
    CHECK(std::ranges::all_of(run_set(), legal));
    CHECK(std::ranges::all_of(artifact_free_cells(), legal));
    CHECK(std::ranges::all_of(schema_shape_cells(), legal));
}

TEST_CASE("the selected cells cover every pair of axis values that a legal cell holds", "[feature_matrix]")
{
    const std::set<axis_pair> possible = covered_pairs(legal_cells());
    CHECK(covered_pairs(pairwise_cells(legal_cells())) == possible);
    CHECK(covered_pairs(run_set()) == possible);
}

TEST_CASE("splitting a selection keeps every cell once", "[feature_matrix]")
{
    const cell_split split = split_by(run_set(), hot_spot);
    CHECK(split.listed.size() == 780);
    CHECK(split.unlisted.size() == 20);
    CHECK(std::ranges::none_of(split.unlisted, hot_spot));
}
