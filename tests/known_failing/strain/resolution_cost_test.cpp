#include "known_failing/strain/counted_allocation.h"
#include "known_failing/strain/strain_test_support.h"

#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

// Doubling the routes doubles linear work and quadruples quadratic work.
constexpr double linear_growth_limit = 2.5;

constexpr std::array<std::size_t, 3> route_counts{50, 100, 200};

runtime_source routes(server_shape shape, std::size_t count)
{
    const std::string server = server_path(shape);
    runtime_source    source({{server + "/name", "primary"}});
    for(std::size_t ordinal = 0; ordinal != count; ++ordinal)
        source.set(server + "/route[" + std::to_string(ordinal) + "]/port", "1");
    return source;
}

uint64_t allocations_to_load(server_shape shape, std::size_t count)
{
    const config_space space = server_space(shape);
    source_stack       stack{routes(shape, count)};
    const uint64_t     before = allocation_calls();
    const load_result  loaded = load_config(space, stack);
    const uint64_t     calls  = allocation_calls() - before;
    REQUIRE(loaded);
    return calls;
}

std::vector<uint64_t> allocations_by_size(server_shape shape)
{
    std::vector<uint64_t> allocations;
    for(const std::size_t count : route_counts)
        allocations.push_back(allocations_to_load(shape, count));
    return allocations;
}

double last_growth(const std::vector<uint64_t> &allocations)
{
    return static_cast<double>(allocations[2]) / static_cast<double>(allocations[1]);
}

}

TEST_CASE("resolving the instances of a strain costs linear work", "[known_failing][strain][!shouldfail]")
{
    const std::vector<uint64_t> allocations = allocations_by_size(server_shape::strain);
    CAPTURE(allocations);
    REQUIRE(last_growth(allocations) < linear_growth_limit);
}

TEST_CASE("every route of a strain and of a plain server resolves", "[strain]")
{
    for(const server_shape shape : {server_shape::strain, server_shape::plain})
        for(const std::size_t count : route_counts)
        {
            source_stack      stack{routes(shape, count)};
            const load_result loaded = load_config(server_space(shape), stack);
            REQUIRE(loaded);
            REQUIRE(loaded->get_all("cluster/server/route/port").size() == count);
        }
}

TEST_CASE("resolving the instances of a plain server costs linear work", "[strain]")
{
    const std::vector<uint64_t> allocations = allocations_by_size(server_shape::plain);
    CAPTURE(allocations);
    REQUIRE(last_growth(allocations) < linear_growth_limit);
}
