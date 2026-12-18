#include "known_failing/strain/counted_allocation.h"

#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/resolution_context.h"
#include "nucleus/resolve/reference_resolution.h"

#include "nucleus/config.h"
#include "nucleus/identity.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/group_enforcer.h"
#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/constraint_group.h"
#include "nucleus/schema/schema_validation.h"
#include "nucleus/schema/converter_registry.h"

#include "nucleus/config_source/source_handle.h"

#include "nucleus/tokenizer/tokenizer_registry.h"
#include "nucleus/tokenizer/substitution_budget.h"
#include "nucleus/tokenizer/tree_tokenizer_registry.h"

#include <catch2/catch_test_macros.hpp>

#include <span>
#include <string>
#include <vector>
#include <cstdint>
#include <utility>
#include <optional>

using namespace nucleus;

namespace {

constexpr std::int32_t fields = 2000;

using entries = std::vector<std::pair<std::string, std::string>>;

entries plain_entries()
{
    entries plain;
    for(std::int32_t field = 0; field < fields; ++field)
        plain.emplace_back("cluster/server/f" + std::to_string(field), "v");
    return plain;
}

void declare(schema_registry &schema)
{
    const anchor below_server = anchor::keyspace("cluster/server");
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), element("tls", below_server),
                                      element("ca", anchor::keyspace("cluster/server/tls"))})
        REQUIRE(schema.attach(each));
    for(std::int32_t field = 0; field < fields; ++field)
        REQUIRE(schema.attach(element("f" + std::to_string(field), below_server)));
}

void sliced(resolution_context &context, std::span<resolution_context::layered_handle> layers)
{
    REQUIRE(context.fold(layers));
    REQUIRE(context.merge_keyed_collections());
    REQUIRE(context.slice());
    REQUIRE(context.apply_deferred_cli_overrides());
}

// What the reference pass alone spends on the keyspace that the load builds.
std::uint64_t spent_by_references_alone(const tree_tokenizer_registry &tree_tokenizer)
{
    keyspace building;
    for(const auto &[path, text] : plain_entries())
        building.set(key_path::parse(path).value(), value::owned(text));
    substitution_budget  budget(default_expansion_budget);
    reference_resolution references(building, tree_tokenizer, budget);
    const std::uint64_t  before   = known_failing::allocation_calls();
    const auto           resolved = references.resolve();
    const std::uint64_t  spent    = known_failing::allocation_calls() - before;
    REQUIRE(resolved);
    return spent;
}

struct validation_cost
{
    std::uint64_t gate;
    std::uint64_t snapshot;
    std::uint64_t groups;
};

// freeze() copies what a group snapshot copies, since nothing is converted yet.
validation_cost measured(resolution_context &context, const schema_registry &schema)
{
    std::uint64_t   before = known_failing::allocation_calls();
    const auto      valid  = context.validate();
    validation_cost cost{known_failing::allocation_calls() - before, 0, 0};
    before                                         = known_failing::allocation_calls();
    const config frozen                            = context.freeze();
    cost.snapshot                                  = known_failing::allocation_calls() - before;
    before                                         = known_failing::allocation_calls();
    const std::vector<schema_violation> violations = group_enforcer::validate(schema, frozen);
    cost.groups                                    = known_failing::allocation_calls() - before;
    REQUIRE(valid);
    REQUIRE(violations.empty());
    return cost;
}

validation_cost validated(const schema_registry &schema)
{
    tokenizer_registry                              tokenizer;
    converter_registry                              converters;
    tree_tokenizer_registry                         tree_tokenizer;
    resolution_context                              context(schema, tokenizer, converters, tree_tokenizer);
    source_handle                                   source{runtime_source(plain_entries())};
    std::vector<resolution_context::layered_handle> layers{{&source, 0, "stack[0]", owner_token{}, std::nullopt, std::nullopt, nullptr}};
    sliced(context, layers);
    REQUIRE(context.resolve_references());
    return measured(context, schema);
}

}

TEST_CASE("a load that admits no empty container element spends nothing on withdrawing one", "[schema][structural][cost]")
{
    schema_registry         schema;
    tokenizer_registry      tokenizer;
    converter_registry      converters;
    tree_tokenizer_registry tree_tokenizer;
    declare(schema);
    resolution_context                              context(schema, tokenizer, converters, tree_tokenizer);
    source_handle                                   source{runtime_source(plain_entries())};
    std::vector<resolution_context::layered_handle> layers{{&source, 0, "stack[0]", owner_token{}, std::nullopt, std::nullopt, nullptr}};
    sliced(context, layers);

    const std::uint64_t before   = known_failing::allocation_calls();
    const auto          resolved = context.resolve_references();
    const std::uint64_t spent    = known_failing::allocation_calls() - before;
    REQUIRE(resolved);
    const std::uint64_t alone = spent_by_references_alone(tree_tokenizer);
    CAPTURE(spent, alone);
    // A pass that looked at every path would spend at least one allocation on each of them.
    CHECK(spent <= alone + 8);
}

TEST_CASE("a load with constraint groups and no empty container element builds one group snapshot", "[schema][structural][cost]")
{
    schema_registry plain;
    schema_registry grouped;
    declare(plain);
    declare(grouped);
    REQUIRE(grouped.attach_constraint_group(exclusion_group("credentials", anchor::keyspace("cluster/server")).members({"tls", "f0"}).at_least(1)));

    const validation_cost without = validated(plain);
    const validation_cost with    = validated(grouped);
    CAPTURE(without.gate, with.gate, with.snapshot, with.groups);
    CHECK(with.gate <= without.gate + with.snapshot + with.groups);
}
