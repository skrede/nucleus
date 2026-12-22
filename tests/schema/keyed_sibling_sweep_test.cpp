#include "known_failing/keyed/keyed_test_support.h"

#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/cli_surface.h"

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

config_space rack_space(merge_mode mode)
{
    const anchor         below_node   = anchor::keyspace("cluster/rack/node");
    const anchor         below_output = anchor::keyspace("cluster/rack/node/output");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), repeated_element("rack", anchor::keyspace("cluster")),
                                      element("label", anchor::keyspace("cluster/rack")), repeated_element("node", anchor::keyspace("cluster/rack")),
                                      element("label", below_node), merging(repeated_element("output", below_node), mode), element("name", below_output),
                                      element("path", below_output)})
        REQUIRE(builder.register_element(each));
    if(mode != merge_mode::replace_by_ordinal)
        REQUIRE(builder.register_identity_group(identity_group("outputs", below_node).members({"output"}).field("name")));
    return builder_result_test::built(builder);
}

fields in_rack(const fields &content)
{
    fields entries;
    for(const auto &[path, text] : content)
        entries.emplace_back("cluster/rack[0]/" + path, text);
    return entries;
}

const fields two_nodes{{"label", "R"}, {"node[0]/label", "A"}, {"node[0]/output[0]/name", "a"}, {"node[0]/output[1]/name", "b"}, {"node[1]/label", "B"}, {"node[1]/output[0]/name", "c"}};

std::string layered(merge_mode mode, const fields &upper)
{
    return outcome(load_config(rack_space(mode), source_stack{runtime_source(in_rack(two_nodes)), runtime_source(in_rack(upper))}));
}

std::string overridden_after_replacement(merge_mode mode)
{
    const config_space space = rack_space(mode);
    argv_source        argv(std::vector<std::string>{"--cluster-rack-0-node-0-output-0-path=p"});
    argv.recognize_with(recognizer_of(space));
    runtime_source upper(in_rack({{"node[0]/label", "N"}, {"node[0]/output[0]/name", "x"}}));
    return outcome(load_config(space, source_stack{runtime_source(in_rack(two_nodes)), std::move(upper), std::move(argv)}));
}

std::string under_endpoints(merge_mode mode, const fields &upper)
{
    const config_space space = keyed_space(mode, {element("label", anchor::keyspace("endpoints"))});
    runtime_source     lower({{"endpoints/output[0]/name", "a"}, {"endpoints/output[1]/name", "b"}});
    return outcome(load_config(space, source_stack{std::move(lower), runtime_source(upper)}));
}

}

TEST_CASE("an argv ordinal override patches the keyed instance a higher layer left after replacing its parent", "[keyed][argv]")
{
    const std::string control = overridden_after_replacement(merge_mode::replace_by_ordinal);
    CHECK(control == "loaded cluster/rack[0]/label=R cluster/rack[0]/node[0]/label=N cluster/rack[0]/node[0]/output[0]/name=x "
                     "cluster/rack[0]/node[0]/output[0]/path=p cluster/rack[0]/node[1]/label=B cluster/rack[0]/node[1]/output[0]/name=c");
    for(const merge_mode mode : keyed_modes)
    {
        CAPTURE(mode);
        CHECK(overridden_after_replacement(mode) == control);
    }
}

TEST_CASE("a plain field of an element that does not repeat replaces none of its keyed collection", "[keyed]")
{
    for(const merge_mode mode : keyed_modes)
    {
        CAPTURE(mode);
        CHECK(under_endpoints(mode, {{"endpoints/label", "L"}}) == "loaded endpoints/label=L endpoints/output[0]/name=a endpoints/output[1]/name=b");
        CHECK(under_endpoints(mode, {{"endpoints/label", "L"}, {"endpoints/output[0]/name", "c"}}) ==
              "loaded endpoints/label=L endpoints/output[0]/name=a endpoints/output[1]/name=b endpoints/output[2]/name=c");
    }
}

TEST_CASE("a replaced instance takes the keyed collections of every instance beneath it", "[keyed]")
{
    const std::string rack_replaced = layered(merge_mode::replace_by_ordinal, {{"label", "S"}});
    const std::string node_replaced = layered(merge_mode::replace_by_ordinal, {{"node[0]/label", "C"}});
    CHECK(rack_replaced == "loaded cluster/rack[0]/label=S");
    CHECK(node_replaced == "loaded cluster/rack[0]/label=R cluster/rack[0]/node[0]/label=C cluster/rack[0]/node[1]/label=B "
                           "cluster/rack[0]/node[1]/output[0]/name=c");
    for(const merge_mode mode : keyed_modes)
    {
        CAPTURE(mode);
        CHECK(layered(mode, {{"label", "S"}}) == rack_replaced);
        CHECK(layered(mode, {{"node[0]/label", "C"}}) == node_replaced);
    }
}
