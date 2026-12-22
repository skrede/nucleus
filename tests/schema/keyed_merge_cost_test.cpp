#include "known_failing/strain/counted_allocation.h"

#include "support/builder_result_test_support.h"

#include "nucleus/resolve/resolution_context.h"

#include "nucleus/config.h"
#include "nucleus/identity.h"
#include "nucleus/config_space.h"
#include "nucleus/strain_scope.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"
#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/converter_registry.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include "nucleus/tokenizer/tokenizer_registry.h"
#include "nucleus/tokenizer/tree_tokenizer_registry.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>

using namespace nucleus;

namespace {

using fields = std::vector<std::pair<std::string, std::string>>;

// Doubling the nodes doubles linear work and quadruples quadratic work.
constexpr double linear_growth_limit = 2.5;

constexpr std::array<std::size_t, 3> node_counts{100, 200, 400};

const anchor below_node = anchor::keyspace("cluster/node");

std::vector<schema_element> node_elements()
{
    return {element("cluster", anchor::root()), repeated_element("node", anchor::keyspace("cluster")), element("label", below_node),
            merging(repeated_element("output", below_node), merge_mode::unite), element("name", anchor::keyspace("cluster/node/output"))};
}

identity_group_spec outputs_group()
{
    return identity_group("outputs", below_node).members({"output"}).field("name");
}

// Every node of the base holds a label and outputs a and b; the upper layer replaces every node with its own label and output x.
std::pair<fields, fields> replaced_nodes(std::size_t count)
{
    std::pair<fields, fields> layers;
    for(std::size_t ordinal = 0; ordinal != count; ++ordinal)
    {
        const std::string node = "cluster/node[" + std::to_string(ordinal) + "]";
        layers.first.insert(layers.first.end(), {{node + "/label", "L"}, {node + "/output[0]/name", "a"}, {node + "/output[1]/name", "b"}});
        layers.second.insert(layers.second.end(), {{node + "/label", "N"}, {node + "/output[0]/name", "x"}});
    }
    return layers;
}

std::uint64_t allocations_to_load(std::size_t count)
{
    config_space_builder builder;
    for(const schema_element &each : node_elements())
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_identity_group(outputs_group()));
    const config_space space = builder_result_test::built(builder);
    auto [lower, upper]      = replaced_nodes(count);
    source_stack        stack{runtime_source(std::move(lower)), runtime_source(std::move(upper))};
    const std::uint64_t before = known_failing::allocation_calls();
    const load_result   loaded = load_config(space, stack);
    const std::uint64_t calls  = known_failing::allocation_calls() - before;
    REQUIRE(loaded);
    REQUIRE(loaded->get_all("cluster/node/output/name").size() == count);
    return calls;
}

// A primary key declared elsewhere makes file_level leave the sweep of an inheritance-chain layer uncounted.
void declare_with_a_primary_key(schema_registry &schema)
{
    for(const schema_element &each : node_elements())
        REQUIRE(schema.attach(each));
    REQUIRE(schema.attach(element("server", anchor::keyspace("cluster"))));
    REQUIRE(schema.attach(primary_key_element("name", anchor::keyspace("cluster/server"))));
    REQUIRE(schema.attach_identity_group(outputs_group()));
}

fields listed(const config &frozen)
{
    fields laid;
    for(const std::string &path : frozen.keys())
        laid.emplace_back(path + " from " + frozen.provenance_of(path)->layer, frozen.get(path).value_or(""));
    return laid;
}

// The upper layer is an inheritance-chain layer that replaces node[0].
fields frozen_after(const std::vector<strain_scope_policy> &merges)
{
    schema_registry         schema;
    tokenizer_registry      tokenizer;
    converter_registry      converters;
    tree_tokenizer_registry tree_tokenizer;
    declare_with_a_primary_key(schema);
    resolution_context                              context(schema, tokenizer, converters, tree_tokenizer);
    const fields                                    base{{"cluster/node[0]/label", "L"}, {"cluster/node[0]/output[0]/name", "a"}, {"cluster/node[1]/output[0]/name", "b"}};
    source_handle                                   lower{runtime_source(base)};
    source_handle                                   upper{runtime_source({{"cluster/node[0]/label", "N"}, {"cluster/node[1]/output[0]/name", "c"}})};
    std::vector<resolution_context::layered_handle> layers{{&lower, 0, "stack[0]", owner_token{}, std::nullopt, std::nullopt, nullptr},
                                                           {&upper, 1, "stack[1]", owner_token{}, std::size_t{0}, std::nullopt, nullptr}};
    REQUIRE(context.fold(layers));
    for(const strain_scope_policy policy : merges)
        REQUIRE(context.merge_keyed_collections(policy));
    REQUIRE(context.slice());
    REQUIRE(context.apply_deferred_cli_overrides());
    REQUIRE(context.resolve_references());
    return listed(context.freeze());
}

}

TEST_CASE("resolving keyed collections nested in replaced instances costs linear work", "[keyed][cost]")
{
    std::vector<std::uint64_t> allocations;
    for(const std::size_t count : node_counts)
        allocations.push_back(allocations_to_load(count));
    CAPTURE(allocations);
    REQUIRE(static_cast<double>(allocations[2]) / static_cast<double>(allocations[1]) < linear_growth_limit);
}

TEST_CASE("merging keyed collections again lays the configuration that the last merge alone lays", "[keyed]")
{
    const strain_scope_policy closed = strain_scope_policy::space_open_container_closed;
    const fields              once   = frozen_after({closed});
    CHECK(once == fields{{"cluster/node[0]/label from stack[1]", "N"}, {"cluster/node[1]/output[0]/name from stack[0]", "b"}, {"cluster/node[1]/output[1]/name from stack[1]", "c"}});
    CHECK(frozen_after({closed, closed}) == once);
    fields kept_beside = once;
    kept_beside.insert(kept_beside.begin() + 1, {"cluster/node[0]/output[0]/name from stack[0]", "a"});
    CHECK(frozen_after({strain_scope_policy::file_level}) == kept_beside);
    CHECK(frozen_after({strain_scope_policy::file_level, closed}) == once);
}
