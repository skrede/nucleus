#include "support/builder_result_test_support.h"

#include "known_failing/strain/counted_allocation.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>
#include <cstddef>
#include <cstdint>
#include <utility>

using namespace nucleus;

namespace {

// Doubling the segments doubles linear work and quadruples quadratic work.
constexpr double linear_growth_limit = 2.5;

constexpr std::array<std::size_t, 3> segment_counts{250, 500, 1000};

load_result load_with_alias(std::string alias)
{
    const config_space space = builder_result_test::built(config_space_builder{});
    runtime_source     source;
    source.set("cluster/port", "1");
    source.set("cluster/server/port", "2");
    source.set("cluster/server/alias", std::move(alias));
    return load_config(space, source_stack{std::move(source)}, {});
}

void require_result(const std::string &alias, const std::string &expected)
{
    const load_result loaded = load_with_alias(alias);
    CAPTURE(alias);
    INFO((loaded ? std::string{} : loaded.error().message));
    REQUIRE(loaded);
    CHECK(loaded->get("cluster/server/alias") == expected);
}

void require_refused(const std::string &alias, const std::string &message)
{
    const load_result loaded = load_with_alias(alias);
    CAPTURE(alias);
    REQUIRE_FALSE(loaded);
    CAPTURE(loaded.error().message);
    CHECK(loaded.error().code == errc::unresolved_token);
    CHECK(loaded.error().message.find(message) != std::string::npos);
}

// Every segment is longer than the buffer inside a std::string, so each copy of one calls the allocator.
std::uint64_t allocations_to_load(std::size_t segments)
{
    std::string alias = "${rel:";
    for(std::size_t i = 0; i != segments; ++i)
        alias += "a_segment_that_no_small_string_buffer_holds/";
    alias += "port ?? \"absent\"}";

    const std::uint64_t before = known_failing::allocation_calls();
    const load_result   loaded = load_with_alias(std::move(alias));
    const std::uint64_t calls  = known_failing::allocation_calls() - before;
    REQUIRE(loaded);
    CHECK(loaded->get("cluster/server/alias") == "absent");
    return calls;
}

}

TEST_CASE("a relative path costs linear work in its segments", "[reference][rel][cost]")
{
    std::array<std::uint64_t, segment_counts.size()> allocations{};
    for(std::size_t i = 0; i != segment_counts.size(); ++i)
        allocations[i] = allocations_to_load(segment_counts[i]);
    CAPTURE(allocations);
    for(std::size_t i = 1; i != segment_counts.size(); ++i)
        CHECK(static_cast<double>(allocations[i]) / static_cast<double>(allocations[i - 1]) < linear_growth_limit);
}

TEST_CASE("dots and empty segments of a relative path move as in a file path", "[reference][rel]")
{
    require_result("${rel:./port}", "2");
    require_result("${rel:../port}", "1");
    require_result("${rel:.././server/port}", "2");
    require_result("${rel:/port}", "2");
    require_result("${rel:..//port/}", "1");
}

TEST_CASE("a relative path above the root is refused by its text", "[reference][rel]")
{
    require_refused("${rel:../../../port}", "relative reference '../../../port' walks above the configuration root");
    require_refused("${rel:a/../../../../port}", "relative reference 'a/../../../../port' walks above the configuration root");
}

TEST_CASE("a segment of a relative path is looked up without a check of its form", "[reference][rel]")
{
    require_refused("${rel:port[x}", "absent relative reference target 'cluster/server/port[x'");
}
