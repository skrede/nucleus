#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/config_space.h"
#include "nucleus/strain_scope.h"

#include "nucleus/argv/argv_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using flags  = std::vector<std::string>;
using values = std::vector<std::pair<std::string, std::string>>;

struct gap_case
{
    values      routes;
    flags       given;
    std::string reference;
    // What the server `b` loads for the reference.
    std::string text;
};

const values two_routes{{"cluster/node[0]/route[0]/id", "p"}, {"cluster/node[0]/route[1]/id", "q"}};

// cluster / {node[] / {port, route[] merged by id / {id, v}}, server (keyed by name) / user}
config_space routed_space(merge_mode mode, bool unique)
{
    const anchor         cluster = anchor::keyspace("cluster");
    const anchor         node    = anchor::keyspace("cluster/node");
    const anchor         route   = anchor::keyspace("cluster/node/route");
    const anchor         server  = anchor::keyspace("cluster/server");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), repeated_element("node", cluster), element("port", node), merging(repeated_element("route", node), mode), element("id", route), element("v", route),
                                      element("server", cluster), primary_key_element("name", server), unique ? unique_element("user", server) : element("user", server)})
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_identity_group(identity_group("routes", node).members({"route"}).field("id")));
    return builder_result_test::built(builder);
}

load_result load_of(const gap_case &input, const config_space &space, const load_options &options, const std::string &user_of_a)
{
    values base = input.routes;
    base.insert(base.end(), {{"cluster/node[0]/port", "1"}, {"cluster/server/a/user", user_of_a}, {"cluster/server/b/user", input.reference}});
    return load_config(space, source_stack{runtime_source(base), argv_source(input.given)}, options);
}

}

// docs/api-using.md, "Keying model: primary key, uniqueness, strains": a unique field is compared as the server would load it.
TEST_CASE("a unique field that reads an entry which an override added behind a gap is compared as it loads", "[schema][unique][argv][merge]")
{
    const auto         mode     = GENERATE(merge_mode::replace_by_key, merge_mode::unite);
    const auto         scope    = GENERATE(strain_scope_policy::file_level, strain_scope_policy::space_open_container_closed, strain_scope_policy::container_open_until_next_strain);
    const auto         selected = GENERATE(as<std::string>(), "a", "b");
    const load_options options{.selection = selected, .scope = scope};
    const config_space unique = routed_space(mode, true);
    const config_space plain  = routed_space(mode, false);
    for(const gap_case &each : {gap_case{{}, {"--cluster-node-0-route[2]-id=x"}, "${abs:cluster/node[0]/route[0]/id}", "x"},
                                {{}, {"--cluster-node-0-route[2]-id=x"}, "${abs:cluster/node[0]/route[2]/id ?? \"none\"}", "none"},
                                {two_routes, {"--cluster-node-0-route[7]-id=x"}, "${abs:cluster/node[0]/route[2]/id}", "x"},
                                {two_routes, {"--cluster-node-0-route[7]-id=y", "--cluster-node-0-route[9]-id=z", "--cluster-node-0-route[9]-v=x"}, "${abs:cluster/node[0]/route[3]/v}", "x"},
                                {two_routes, {"--cluster-node-0-route[7]-id=y", "--cluster-node-0-route-2-v=x"}, "${abs:cluster/node[0]/route[2]/v}", "x"}})
    {
        CAPTURE(each.given, each.reference, selected);
        const std::string other  = each.text == "x" ? "other" : "x";
        const load_result unlike = load_of(each, unique, options, other);
        REQUIRE(unlike);
        CHECK(unlike->get("cluster/server/user") == (selected == "a" ? other : each.text));
        CHECK(load_of(each, plain, options, each.text));
        CHECK(outcome_with_reason(load_of(each, unique, options, each.text)) ==
              "layering_violation: unique field 'user' in container 'cluster/server' has duplicate value '" + each.text + "' across instances: 'a', 'b'");
    }
}
