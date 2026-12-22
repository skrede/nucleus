#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using fields = std::vector<std::pair<std::string, std::string>>;

const merge_mode keyed_modes[] = {merge_mode::unite, merge_mode::replace_by_key};

config_space node_space(merge_mode mode)
{
    const anchor         below_node   = anchor::keyspace("cluster/node");
    const anchor         below_output = anchor::keyspace("cluster/node/output");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), repeated_element("node", anchor::keyspace("cluster")), element("label", below_node),
                                      element("tls", below_node), element("ca", anchor::keyspace("cluster/node/tls")),
                                      merging(repeated_element("output", below_node), mode), element("name", below_output),
                                      unique_element("port", below_output)})
        REQUIRE(builder.register_element(each));
    if(mode != merge_mode::replace_by_ordinal)
        REQUIRE(builder.register_identity_group(identity_group("outputs", below_node).members({"output"}).field("name")));
    return builder_result_test::built(builder);
}

fields on_node(const fields &content)
{
    fields entries;
    for(const auto &[path, text] : content)
        entries.emplace_back("cluster/node[0]/" + path, text);
    return entries;
}

load_result layered(merge_mode mode, const fields &lower, const fields &upper)
{
    return load_config(node_space(mode), source_stack{runtime_source(on_node(lower)), runtime_source(on_node(upper))});
}

std::string loaded(merge_mode mode, const fields &lower, const fields &upper)
{
    return outcome(layered(mode, lower, upper));
}

const fields labeled_with_two_outputs{{"label", "L"}, {"output[0]/name", "a"}, {"output[1]/name", "b"}};

void check_duplicate(const load_result &result)
{
    REQUIRE_FALSE(result);
    CAPTURE(result.error().message);
    CHECK(result.error().code == errc::schema_violation);
    CHECK(result.error().message.find("has duplicate value") != std::string::npos);
}

xml_source document(const std::string &node)
{
    return xml_source::from(xml_source_options::of_string("<cluster><node>" + node + "</node></cluster>"));
}

std::string over_an_empty_element(merge_mode mode)
{
    const std::string base = "<label>L</label><output><name>a</name></output><output><name>b</name></output>";
    return outcome(load_config(node_space(mode), source_stack{document(base), document("<tls/>")}));
}

}

// The innermost instance the path names is the unit the layer replaces (docs/api-using.md, "Repeated elements").
TEST_CASE("a layer that writes only into a nested keyed collection merges it and keeps the instance", "[keyed]")
{
    const std::string kept = "loaded cluster/node[0]/label=L cluster/node[0]/output[0]/name=a cluster/node[0]/output[1]/name=b "
                             "cluster/node[0]/output[2]/name=x";
    for(const merge_mode mode : keyed_modes)
        CHECK(loaded(mode, labeled_with_two_outputs, {{"output[0]/name", "x"}}) == kept);
}

TEST_CASE("a layer that writes a plain field of an instance replaces the keyed collections in it", "[keyed]")
{
    for(const merge_mode mode : keyed_modes)
    {
        CAPTURE(mode);
        CHECK(loaded(mode, labeled_with_two_outputs, {{"label", "N"}}) == "loaded cluster/node[0]/label=N");
        const std::string replaced = "loaded cluster/node[0]/label=N cluster/node[0]/output[0]/name=x";
        CHECK(loaded(mode, labeled_with_two_outputs, {{"label", "N"}, {"output[0]/name", "x"}}) == replaced);
        CHECK(loaded(mode, labeled_with_two_outputs, {{"output[0]/name", "x"}, {"label", "N"}}) == replaced);
    }
}

TEST_CASE("under unite a layer that replaces the instance may supply a key the lower instance held", "[keyed]")
{
    const fields lower{{"label", "L"}, {"output[0]/name", "a"}, {"output[0]/port", "1"}};
    CHECK(loaded(merge_mode::unite, lower, {{"label", "N"}, {"output[0]/name", "a"}}) == "loaded cluster/node[0]/label=N cluster/node[0]/output[0]/name=a");
}

TEST_CASE("a layer that writes another instance keeps the keyed collections of the first", "[keyed]")
{
    const std::string kept = "loaded cluster/node[0]/label=L cluster/node[0]/output[0]/name=a cluster/node[0]/output[1]/name=b cluster/node[1]/label=N";
    for(const merge_mode mode : keyed_modes)
    {
        runtime_source lower(on_node(labeled_with_two_outputs));
        runtime_source upper({{"cluster/node[1]/label", "N"}});
        CHECK(outcome(load_config(node_space(mode), source_stack{std::move(lower), std::move(upper)})) == kept);
    }
}

TEST_CASE("unique compares the outputs that load after the merge", "[keyed]")
{
    check_duplicate(layered(merge_mode::unite, {{"output[0]/name", "b"}, {"output[0]/port", "1"}}, {{"output[0]/name", "a"}, {"output[0]/port", "1"}}));
    const fields replaced{{"output[0]/name", "a"}, {"output[0]/port", "1"}};
    CHECK(loaded(merge_mode::unite, replaced, {{"label", "N"}, {"output[0]/name", "b"}, {"output[0]/port", "1"}}) ==
          "loaded cluster/node[0]/label=N cluster/node[0]/output[0]/name=b cluster/node[0]/output[0]/port=1");
}

TEST_CASE("under replace_by_key unique compares the replacing instance and not the replaced one", "[keyed]")
{
    const fields lower{{"output[0]/name", "a"}, {"output[0]/port", "1"}, {"output[1]/name", "b"}, {"output[1]/port", "2"}};
    check_duplicate(layered(merge_mode::replace_by_key, lower, {{"output[0]/name", "a"}, {"output[0]/port", "2"}}));
}

// Unite refuses a key a lower layer introduced, so the lower instance is the only one of its key and keeps its value.
TEST_CASE("under unite unique compares the value of a lower same-key instance", "[keyed]")
{
    const fields lower{{"output[0]/name", "a"}, {"output[0]/port", "1"}};
    check_duplicate(layered(merge_mode::unite, lower, {{"output[0]/name", "b"}, {"output[0]/port", "1"}}));
    const load_result resupplied = layered(merge_mode::unite, lower, {{"output[0]/name", "a"}, {"output[1]/name", "b"}, {"output[1]/port", "1"}});
    REQUIRE_FALSE(resupplied);
    CHECK(resupplied.error().code == errc::layering_violation);
    CHECK(resupplied.error().message.find("introduced at two layers") != std::string::npos);
}

TEST_CASE("an empty container element written into an instance replaces nothing of it", "[keyed]")
{
    const std::string kept = over_an_empty_element(merge_mode::replace_by_ordinal);
    CHECK(kept == "loaded cluster/node[0]/label=L cluster/node[0]/output[0]/name=a cluster/node[0]/output[1]/name=b");
    for(const merge_mode mode : keyed_modes)
        CHECK(over_an_empty_element(mode) == kept);
}
