#include "argv/anchored_flag_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/argv_emitter.h"

#include "nucleus/env/env_source.h"
#include "nucleus/env/env_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <string>
#include <vector>
#include <sstream>
#include <utility>

using namespace nucleus;
using namespace nucleus::anchored_flag_test;

namespace {

const values one_port{{"cluster/node[0]/port", "1"}};
const values two_routes{{"cluster/node[0]/port", "1"}, {"cluster/node[0]/route[0]/id", "a"}, {"cluster/node[0]/route[1]/id", "b"}};

// cluster / {node[] / {port, route[] / {id, v}}, route[] / {id, v}}, both kinds of routes merged by `mode`
config_space routed_space(merge_mode mode)
{
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), repeated_element("node", anchor::keyspace("cluster")), element("port", anchor::keyspace("cluster/node"))})
        REQUIRE(builder.register_element(each));
    for(const std::string home : {"cluster", "cluster/node"})
    {
        const anchor route = anchor::keyspace(home + "/route");
        for(const schema_element &each : {merging(repeated_element("route", anchor::keyspace(home)), mode), element("id", route), element("v", route)})
            REQUIRE(builder.register_element(each));
        REQUIRE(builder.register_identity_group(identity_group(home + " routes", anchor::keyspace(home)).members({"route"}).field("id")));
    }
    return builder_result_test::built(builder);
}

load_result with_flag(const config_space &space, const values &base, const std::string &flag)
{
    return load_config(space, source_stack{runtime_source(base), argv_source({flag})}, {});
}

source_handle variables_of(const config &from)
{
    const auto text = env::render_document(from);
    REQUIRE(text);
    env_source         variables;
    std::istringstream input(*text);
    for(std::string line; std::getline(input, line);)
        variables.set(line.substr(0, line.find('=')), line.substr(line.find('=') + 1));
    return source_handle(std::move(variables));
}

source_handle flags_of(const config &from)
{
    const auto text = argv::render_document(from);
    REQUIRE(text);
    std::vector<std::string> flags;
    std::istringstream       input(*text);
    for(std::string line; std::getline(input, line);)
        flags.push_back(std::move(line));
    return source_handle(argv_source(std::move(flags)));
}

}

// docs/keyed-composition.md, "The merge key": the instances have contiguous ordinals.
TEST_CASE("an override that adds an entry behind a gap closes the gap", "[argv][ordinal][merge]")
{
    const config_space space = routed_space(GENERATE(merge_mode::replace_by_key, merge_mode::unite));
    const std::string  alone = "loaded cluster/node[0]/port=1 cluster/node[0]/route[0]/id=r";
    const std::string  third = "loaded cluster/node[0]/port=1 cluster/node[0]/route[0]/id=a cluster/node[0]/route[1]/id=b cluster/node[0]/route[2]/id=r";
    for(const auto &[base, expected] : {std::pair<values, std::string>{one_port, alone}, {two_routes, third}})
    {
        CHECK(loaded(space, {}, base, from_root("cluster-node-0-route[7]-id=r")) == expected);
        for(const reader by : readers)
            CHECK(loaded(space, {}, base, flags_beneath(space, by, "cluster/node[0]", {"route[7]-id=r"})) == expected);
    }
}

TEST_CASE("a plain ordinal counts an entry that another flag adds by its place", "[argv][ordinal][merge]")
{
    const config_space space = routed_space(GENERATE(merge_mode::replace_by_key, merge_mode::unite));
    const auto         flags = [](const std::string &counted)
    { return source_handle(argv_source({"--cluster-node-0-route[7]-id=r", "--cluster-node-0-route-" + counted + "-v=9"})); };
    CHECK(loaded(space, {}, two_routes, flags("2")) == "loaded cluster/node[0]/port=1 cluster/node[0]/route[0]/id=a cluster/node[0]/route[1]/id=b cluster/node[0]/route[2]/id=r cluster/node[0]/route[2]/v=9");
    CHECK(loaded(space, {}, two_routes, flags("7")) == "schema_violation: argv ordinal 7 for 'cluster/node[0]/route' is out of range: 3 instance(s) exist; out of range");
}

TEST_CASE("the artifacts of an entry that an override added replay", "[argv][env][ordinal][merge]")
{
    const std::string  flag     = "--cluster-node-0-route[2]-id=r";
    const config_space space    = routed_space(GENERATE(merge_mode::replace_by_key, merge_mode::unite));
    const load_result  original = with_flag(space, one_port, flag);
    REQUIRE(original);
    CHECK(loaded(space, {}, one_port, variables_of(*original)) == outcome_with_reason(original));
    CHECK(loaded(space, {}, one_port, source_handle(argv_source({flag})), flags_of(*original)) == outcome_with_reason(original));
}

// docs/cli-grammar.md, "Flat replay and repeated anchors", lists this limit.
TEST_CASE("the environment artifact of an entry with a changed identifier keeps the entry of the base", "[argv][env][ordinal][merge]")
{
    const values       base{{"cluster/route[0]/id", "r1"}, {"cluster/route[0]/v", "1"}};
    const config_space space    = routed_space(GENERATE(merge_mode::replace_by_key, merge_mode::unite));
    const load_result  original = with_flag(space, base, "--cluster-route-0-id=r2");
    REQUIRE(original);
    const std::string renamed = "loaded cluster/route[0]/id=r2 cluster/route[0]/v=1";
    CHECK(outcome_with_reason(original) == renamed);
    CHECK(loaded(space, {}, base, flags_of(*original)) == renamed);
    CHECK(loaded(space, {}, {}, variables_of(*original)) == renamed);
    CHECK(loaded(space, {}, base, variables_of(*original)) == "loaded cluster/route[0]/id=r1 cluster/route[0]/v=1 cluster/route[1]/id=r2 cluster/route[1]/v=1");
}
