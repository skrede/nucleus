#include "known_failing/load_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <new>
#include <atomic>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <utility>

namespace {

std::atomic<std::uint64_t> allocations{0};

}

// Counting every allocation measures the work of a load without timing it.
void *operator new(std::size_t size)
{
    ++allocations;
    if(void *block = std::malloc(size == 0 ? 1 : size))
        return block;
    throw std::bad_alloc();
}

void operator delete(void *block) noexcept
{
    std::free(block);
}

void operator delete(void *block, std::size_t) noexcept
{
    std::free(block);
}

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

const anchor below_server = anchor::keyspace("cluster/server");

struct load_input
{
    std::vector<schema_element>                      elements;
    std::vector<std::pair<std::string, std::string>> entries;
};

// No reference reads the fields or the tags, and each field is declared on its own, so the schema grows with the content.
load_input input_of(std::int32_t servers, std::int32_t items)
{
    load_input input{{element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", below_server),
                      element("host", below_server), unique_element("user", below_server), repeated_element("tag", below_server)},
                     {}};
    for(std::int32_t item = 0; item < items; item += 2)
    {
        input.elements.push_back(element("f" + std::to_string(item), anchor::keyspace("cluster")));
        input.entries.emplace_back("cluster/f" + std::to_string(item), "x");
        input.entries.emplace_back("cluster/server/tag[" + std::to_string(item / 2) + "]", "x");
    }
    for(std::int32_t server = 0; server < servers; ++server)
    {
        input.entries.emplace_back("cluster/server/s" + std::to_string(server) + "/host", std::to_string(server));
        input.entries.emplace_back("cluster/server/s" + std::to_string(server) + "/user", "${rel:host}");
    }
    return input;
}

std::uint64_t allocations_of_load(std::int32_t servers, std::int32_t items)
{
    load_input          input  = input_of(servers, items);
    const config_space  space  = sealed_space(input.elements);
    const std::uint64_t before = allocations;
    const load_result   loaded = load_values(space, std::move(input.entries), {.selection = "s0"});
    const std::uint64_t spent  = allocations - before;
    INFO(outcome(loaded).substr(0, 80));
    REQUIRE(loaded);
    CHECK(loaded->get("cluster/server/user") == "0");
    return spent;
}

}

TEST_CASE("comparing the references of keyed instances costs work in proportion to the instances and the content", "[schema][unique]")
{
    const std::uint64_t single = allocations_of_load(100, 1000);
    const std::uint64_t twice  = allocations_of_load(200, 2000);
    CAPTURE(single, twice);
    // Linear work doubles. Work that each instance spends on all the content, or on the whole schema, tends to fourfold and is
    // already past two and a half at these sizes.
    CHECK(2 * twice < 5 * single);
}
