#include "known_failing/load_test_support.h"

#include "known_failing/strain/counted_allocation.h"

#include "nucleus/strain_scope.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>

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
    const std::uint64_t before = known_failing::allocation_calls();
    const load_result   loaded = load_values(space, std::move(input.entries), {.selection = "s0"});
    const std::uint64_t spent  = known_failing::allocation_calls() - before;
    INFO(outcome(loaded).substr(0, 80));
    REQUIRE(loaded);
    CHECK(loaded->get("cluster/server/user") == "0");
    return spent;
}

constexpr std::int32_t literal_servers = 40;
constexpr std::int32_t other_entries   = 3000;

// Each other path is too long for a string's inline buffer under libstdc++, libc++ and MSVC alike. Every load states one user at
// least, so that the validation of a unique field, which reads every path, is paid by both.
std::uint64_t allocations_of_literals(std::int32_t stated)
{
    load_input input{{element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", below_server),
                      element("host", below_server), unique_element("user", below_server)},
                     {}};
    for(std::int32_t item = 0; item < other_entries; ++item)
    {
        const std::string name = "setting_with_a_long_name_" + std::to_string(item);
        input.elements.push_back(element(name, anchor::keyspace("cluster")));
        input.entries.emplace_back("cluster/" + name, "x");
    }
    for(std::int32_t server = 0; server < literal_servers; ++server)
        input.entries.emplace_back("cluster/server/s" + std::to_string(server) + (server < stated ? "/user" : "/host"), "u" + std::to_string(server));
    const config_space  space  = sealed_space(input.elements);
    const std::uint64_t before = known_failing::allocation_calls();
    const load_result   loaded = load_values(space, std::move(input.entries), {.selection = "s0"});
    const std::uint64_t spent  = known_failing::allocation_calls() - before;
    REQUIRE(loaded);
    CHECK(loaded->get("cluster/server/user") == "u0");
    return spent;
}

// The middle document names a server by a reference, and file_level keeps it out of `s0`.
std::map<std::string, std::vector<std::pair<std::string, std::string>>> kept_out_key(std::int32_t servers)
{
    std::map<std::string, std::vector<std::pair<std::string, std::string>>> chain{{"1", {{"cluster/server/s0/user", "u0"}}}, {"2", {{"cluster/server/name", "${rel:host}"}}}, {"3", {}}};
    for(std::int32_t server = 1; server < servers; ++server)
    {
        const std::string name = std::to_string(server);
        chain["3"].emplace_back("cluster/server/s" + name + "/host", name);
        chain["3"].emplace_back("cluster/server/s" + name + "/user", "u" + name);
    }
    return chain;
}

std::uint64_t allocations_of_kept_out_key(std::int32_t servers)
{
    const auto   chain = kept_out_key(servers);
    load_options options;
    options.selection      = "s0";
    options.scope          = strain_scope_policy::file_level;
    options.document_paths = {"1", "2", "3"};
    options.make_document  = [&chain](const std::string &path)
    { return source_handle(runtime_source(chain.at(path))); };
    const config_space  space  = sealed_space({element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", below_server),
                                               element("host", below_server), unique_element("user", below_server)});
    const std::uint64_t before = known_failing::allocation_calls();
    const load_result   loaded = load_config(space, source_stack{}, options);
    const std::uint64_t spent  = known_failing::allocation_calls() - before;
    INFO(outcome(loaded).substr(0, 80));
    REQUIRE(loaded);
    return spent;
}

}

TEST_CASE("naming the server of a kept-out key costs work in proportion to the servers", "[schema][unique]")
{
    const std::uint64_t single = allocations_of_kept_out_key(500);
    const std::uint64_t twice  = allocations_of_kept_out_key(1000);
    CAPTURE(single, twice);
    CHECK(10 * twice <= 22 * single);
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

TEST_CASE("comparing literals that the scope leaves alone opens no preview", "[schema][unique]")
{
    const std::uint64_t compared = allocations_of_literals(literal_servers);
    const std::uint64_t alone    = allocations_of_literals(1);
    CAPTURE(compared, alone);
    // A preview copies every folded path when it opens; a single stated value is never compared.
    CHECK(compared < alone + other_entries);
}
