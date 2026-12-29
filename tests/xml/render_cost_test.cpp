#include "known_failing/load_test_support.h"

#include "known_failing/strain/counted_allocation.h"

#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/xml/xml_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <array>
#include <string>
#include <cstddef>
#include <cstdint>
#include <utility>

using namespace nucleus;

namespace {

// Doubling the siblings doubles linear work and quadruples quadratic work.
constexpr double linear_growth_limit = 2.5;

constexpr std::array<std::size_t, 3> counts{250, 500, 1000};

// A name that fits into the string itself allocates nothing, so a walk over all siblings that copies each name would not be counted.
const std::string list      = "tag_with_a_name_longer_than_any_short_string";
const std::string container = "node_with_a_name_longer_than_any_short_string";

config_space sibling_space()
{
    return known_failing::sealed_space({element("cluster", anchor::root()), repeated_element(list, anchor::keyspace("cluster")),
                                        repeated_element(container, anchor::keyspace("cluster")), element("port", anchor::keyspace("cluster/" + container))});
}

std::uint64_t allocations_to_render(const std::string &name, const std::string &field, std::size_t count)
{
    std::map<std::string, std::string> values;
    for(std::size_t i = 0; i != count; ++i)
        values.emplace("cluster/" + name + "[" + std::to_string(i) + "]" + field, "1");
    const auto          siblings = config::from_values(std::move(values));
    const config_space  space    = sibling_space();
    const std::uint64_t before   = known_failing::allocation_calls();
    const auto          rendered = xml::render_document(siblings.value(), space);
    const std::uint64_t calls    = known_failing::allocation_calls() - before;
    REQUIRE(rendered);
    return calls;
}

void check_linear(const std::string &name, const std::string &field)
{
    std::array<std::uint64_t, counts.size()> allocations{};
    for(std::size_t i = 0; i != counts.size(); ++i)
        allocations[i] = allocations_to_render(name, field, counts[i]);
    CAPTURE(allocations);
    for(std::size_t i = 1; i != counts.size(); ++i)
        CHECK(static_cast<double>(allocations[i]) / static_cast<double>(allocations[i - 1]) < linear_growth_limit);
}

}

TEST_CASE("writing the n elements of a list costs linear work", "[xml][emit][cost]")
{
    check_linear(list, "");
}

TEST_CASE("writing n instances of a repeated container costs linear work", "[xml][emit][cost]")
{
    check_linear(container, "/port");
}
