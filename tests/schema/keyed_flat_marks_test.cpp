#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/capability.h"
#include "nucleus/config_node.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"
#include "nucleus/schema/constraint_group.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/value.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/config_source.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <optional>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using arrivals = std::vector<std::pair<std::string, std::optional<std::string>>>;

const std::optional<std::string> mark = std::nullopt;

// Sends text values and empty container elements in the order given; an absent text is an empty element.
struct marking_source
{
    arrivals entries;

    capability_descriptor capabilities() const { return {capability::nesting, capability::duplicate_keys, capability::ordering}; }

    config_source_result pull() const
    {
        config_source_batch batch;
        for(const auto &[path, text] : entries)
            batch.entries.push_back(make_entry("endpoints/" + path, text ? value::owned(*text) : value::empty_element(), capabilities()));
        return batch;
    }
};

config_space outputs(merge_mode mode)
{
    config_space_builder builder;
    const anchor         below_output = anchor::keyspace("endpoints/output");
    for(const schema_element &each : {element("endpoints", anchor::root()), merging(repeated_element("output", anchor::keyspace("endpoints")), mode),
                                      element("name", below_output), element("tls", below_output), element("ca", anchor::keyspace("endpoints/output/tls")),
                                      element("plain", below_output), element("user", anchor::keyspace("endpoints/output/plain"))})
        REQUIRE(builder.register_element(each));
    if(mode != merge_mode::replace_by_ordinal)
        REQUIRE(builder.register_identity_group(identity_group("names", anchor::keyspace("endpoints")).members({"output"}).field("name")));
    REQUIRE(builder.register_constraint_group(choice("modes", below_output).option(all_of({"tls"})).option(all_of({"plain"})).exactly(1)));
    return builder_result_test::built(builder);
}

// endpoints / server (keyed by key) / output[] merged by name / tls / ca
config_space outputs_of_servers(merge_mode mode)
{
    config_space_builder builder;
    const anchor         server = anchor::keyspace("endpoints/server");
    const anchor         output = anchor::keyspace("endpoints/server/output");
    for(const schema_element &each : {element("endpoints", anchor::root()), element("server", anchor::keyspace("endpoints")), primary_key_element("key", server),
                                      merging(repeated_element("output", server), mode), element("name", output), element("tls", output),
                                      element("ca", anchor::keyspace("endpoints/server/output/tls"))})
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_identity_group(identity_group("names", server).members({"output"}).field("name")));
    return builder_result_test::built(builder);
}

load_result load_marks(arrivals entries, merge_mode mode = merge_mode::unite)
{
    return load_config(outputs(mode), source_stack{marking_source{std::move(entries)}});
}

void check_refused(const load_result &result, errc code, const std::string &fragment)
{
    REQUIRE_FALSE(result);
    CHECK(result.error().code == code);
    CAPTURE(result.error().message);
    CHECK(result.error().message.find(fragment) != std::string::npos);
}

}

TEST_CASE("a flat mark joins the instance the latest identifier opened", "[keyed][flat][group]")
{
    const load_result result = load_marks({{"output/name", "a"}, {"output/tls", mark}, {"output/name", "b"}, {"output/plain", mark}});
    CHECK(outcome(result) == "loaded endpoints/output[0]/name=a endpoints/output[1]/name=b");
    check_refused(load_marks({{"output/name", "a"}, {"output/name", "b"}, {"output/tls", mark}, {"output/plain", mark}}), errc::schema_violation, "exactly 1 active member(s)");
}

TEST_CASE("a flat mark before the first of several identifiers is refused", "[keyed][flat][group]")
{
    CHECK(outcome(load_marks({{"output/tls", mark}, {"output/name", "a"}})) == "loaded endpoints/output[0]/name=a");
    const load_result result = load_marks({{"output/tls", mark}, {"output/name", "a"}, {"output/name", "b"}, {"output/plain", mark}});
    check_refused(result, errc::layering_violation, "before the first");
}

TEST_CASE("the same flat mark twice in one instance is refused", "[keyed][flat][group]")
{
    const load_result result = load_marks({{"output/name", "a"}, {"output/tls", mark}, {"output/tls", mark}});
    check_refused(result, errc::layering_violation, "field 'tls' repeated");
}

TEST_CASE("a flat mark and content of the same container are admitted", "[keyed][flat][group]")
{
    CHECK(outcome(load_marks({{"output/name", "a"}, {"output/tls", mark}, {"output/tls/ca", "c"}})) == "loaded endpoints/output[0]/name=a endpoints/output[0]/tls/ca=c");
}

TEST_CASE("an indexed mark under a keyed collection is stored as without a merge mode", "[keyed][group]")
{
    const arrivals    entries{{"output[0]/name", "a"}, {"output[0]/tls", mark}};
    const load_result keyed   = load_marks(entries);
    const load_result control = load_marks(entries, merge_mode::replace_by_ordinal);
    REQUIRE(keyed);
    REQUIRE(control);
    CHECK(outcome(keyed) == outcome(control));
    CHECK(config_node(&keyed.value(), "endpoints/output[0]/tls").exists() == config_node(&control.value(), "endpoints/output[0]/tls").exists());
}

// An empty container element says nothing that a second one could contradict.
TEST_CASE("one layer may mark a container through the instance and without naming it", "[keyed][group]")
{
    for(const merge_mode mode : {merge_mode::unite, merge_mode::replace_by_key})
    {
        const arrivals    entries{{"server/a/output[0]/name", "x"}, {"server/a/output[0]/tls", mark}, {"server/output[0]/tls", mark}, {"server/output[0]/tls/ca", "c"}};
        const load_result result = load_config(outputs_of_servers(mode), source_stack{marking_source{entries}}, {.selection = "a"});
        CHECK(outcome_with_reason(result) == "loaded endpoints/server/output[0]/name=x endpoints/server/output[0]/tls/ca=c");
    }
}
