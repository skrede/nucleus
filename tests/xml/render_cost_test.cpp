#include "known_failing/load_test_support.h"

#include "known_failing/strain/counted_allocation.h"

#include "nucleus/config.h"
#include "nucleus/format.h"
#include "nucleus/config_space.h"

#include "nucleus/detail/emission_record.h"

#include "nucleus/xml/xml_source.h"
#include "nucleus/xml/xml_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <array>
#include <string>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <functional>

using namespace nucleus;

namespace {

// Doubling the siblings doubles linear work and quadruples quadratic work.
constexpr double linear_growth_limit = 2.5;

constexpr std::array<std::size_t, 3> counts{250, 500, 1000};

// A name that fits into the string itself allocates nothing, so a walk over all siblings that copies each name would not be counted.
const std::string list          = "tag_with_a_name_longer_than_any_short_string";
const std::string container     = "node_with_a_name_longer_than_any_short_string";
const std::string empty_element = "auth_with_a_name_longer_than_any_short_string";

config_space sibling_space()
{
    const anchor below_container = anchor::keyspace("cluster/" + container);
    return known_failing::sealed_space({element("cluster", anchor::root()), repeated_element(list, anchor::keyspace("cluster")),
                                        repeated_element(container, anchor::keyspace("cluster")), element("port", below_container), element(empty_element, below_container),
                                        element("ca", anchor::keyspace("cluster/" + container + "/" + empty_element))});
}

config siblings(const std::string &name, const std::string &field, std::size_t count)
{
    std::map<std::string, std::string> values;
    for(std::size_t i = 0; i != count; ++i)
        values.emplace(nucleus::format("cluster/{}[{}]{}", name, i, field), "1");
    return config::from_values(std::move(values)).value();
}

xml_source nodes(const std::string &content, std::size_t count)
{
    const std::string node = nucleus::format("<{0}><{1}>{2}</{1}></{0}>", container, empty_element, content);
    std::string       text = "<cluster>";
    for(std::size_t i = 0; i != count; ++i)
        text += node;
    return xml_source::from(xml_source_options::of_string(text + "</cluster>"));
}

config with_empty_elements(source_stack layers, std::size_t count)
{
    load_result loaded = load_config(sibling_space(), layers);
    REQUIRE(loaded);
    REQUIRE(detail::emission_record_of(*loaded).marks.size() == count);
    return std::move(loaded).value();
}

std::uint64_t allocations_to_render(const config &from)
{
    const config_space  space    = sibling_space();
    const std::uint64_t before   = known_failing::allocation_calls();
    const auto          rendered = xml::render_document(from, space, "site");
    const std::uint64_t calls    = known_failing::allocation_calls() - before;
    REQUIRE(rendered);
    return calls;
}

void check_linear(const std::function<config(std::size_t)> &configuration_of)
{
    std::array<std::uint64_t, counts.size()> allocations{};
    for(std::size_t i = 0; i != counts.size(); ++i)
        allocations[i] = allocations_to_render(configuration_of(counts[i]));
    CAPTURE(allocations);
    for(std::size_t i = 1; i != counts.size(); ++i)
        CHECK(static_cast<double>(allocations[i]) / static_cast<double>(allocations[i - 1]) < linear_growth_limit);
}

}

TEST_CASE("writing the n elements of a list costs linear work", "[xml][emit][cost]")
{
    check_linear([](std::size_t count)
                 { return siblings(list, "", count); });
}

TEST_CASE("writing n instances of a repeated container costs linear work", "[xml][emit][cost]")
{
    check_linear([](std::size_t count)
                 { return siblings(container, "/port", count); });
}

TEST_CASE("writing n instances that hold an empty element alone costs linear work", "[xml][emit][cost][structural]")
{
    check_linear([](std::size_t count)
                 { return with_empty_elements(source_stack{nodes("", count)}, count); });
}

TEST_CASE("writing n empty elements whose content another layer gives costs linear work", "[xml][emit][cost][structural]")
{
    check_linear([](std::size_t count)
                 { return with_empty_elements(source_stack{nodes("<ca>c</ca>", count), nodes("", count)}, count); });
}
