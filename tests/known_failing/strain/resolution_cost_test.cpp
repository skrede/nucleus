#include "known_failing/strain/counted_allocation.h"
#include "known_failing/strain/strain_test_support.h"

#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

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

constexpr std::array<std::size_t, 3> route_counts{250, 500, 1000};

struct route_layout
{
    std::size_t first;
    bool        overlaid;
};

runtime_source routes(server_shape shape, std::size_t count, std::size_t first)
{
    const std::string server = server_path(shape);
    runtime_source    source({{server + "/name", "primary"}});
    for(std::size_t ordinal = first; ordinal != first + count; ++ordinal)
        source.set(server + "/route[" + std::to_string(ordinal) + "]/port", "1");
    return source;
}

runtime_source overlay(std::size_t count, std::size_t first)
{
    runtime_source source;
    for(std::size_t ordinal = first; ordinal != first + count; ++ordinal)
        source.set("cluster/server/route[" + std::to_string(ordinal) + "]/port", "2");
    return source;
}

source_stack layers(server_shape shape, std::size_t count, const route_layout &layout)
{
    source_stack stack{routes(shape, count, layout.first)};
    if(layout.overlaid)
        stack.push_back(source_handle(overlay(count, layout.first)));
    return stack;
}

uint64_t allocations_to_load(server_shape shape, std::size_t count, const route_layout &layout)
{
    const config_space space  = server_space(shape);
    source_stack       stack  = layers(shape, count, layout);
    const uint64_t     before = allocation_calls();
    const load_result  loaded = load_config(space, stack);
    const uint64_t     calls  = allocation_calls() - before;
    REQUIRE(loaded);
    REQUIRE(loaded->get_all("cluster/server/route/port") == std::vector<std::string>(count, layout.overlaid ? "2" : "1"));
    return calls;
}

void check_linear_growth(server_shape shape, const route_layout &layout)
{
    std::vector<uint64_t> allocations;
    for(const std::size_t count : route_counts)
        allocations.push_back(allocations_to_load(shape, count, layout));
    CAPTURE(layout.first, layout.overlaid, allocations);
    CHECK(static_cast<double>(allocations[1]) / static_cast<double>(allocations[0]) < linear_growth_limit);
    CHECK(static_cast<double>(allocations[2]) / static_cast<double>(allocations[1]) < linear_growth_limit);
}

}

TEST_CASE("resolving the instances of a strain costs linear work", "[strain]")
{
    for(const route_layout &layout : {route_layout{0, false}, route_layout{1, false}, route_layout{0, true}})
        check_linear_growth(server_shape::strain, layout);
}

TEST_CASE("every route of a strain and of a plain server resolves", "[strain]")
{
    for(const server_shape shape : {server_shape::strain, server_shape::plain})
        for(const std::size_t count : route_counts)
        {
            source_stack      stack{routes(shape, count, 0)};
            const load_result loaded = load_config(server_space(shape), stack);
            REQUIRE(loaded);
            REQUIRE(loaded->get_all("cluster/server/route/port").size() == count);
        }
}

TEST_CASE("resolving the instances of a plain server costs linear work", "[strain]")
{
    check_linear_growth(server_shape::plain, {0, false});
}
