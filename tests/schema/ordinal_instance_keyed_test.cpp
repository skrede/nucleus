#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using values = std::vector<std::pair<std::string, std::string>>;

constexpr merge_mode modes[] = {merge_mode::unite, merge_mode::replace_by_key};

// cluster / server (keyed by name) / {host, route[] merged by id / {port, method}, node[] / {label, output[] merged by id / port}}
config_space server_space(merge_mode mode)
{
    const anchor         server = anchor::keyspace("cluster/server");
    const anchor         route  = anchor::keyspace("cluster/server/route");
    const anchor         node   = anchor::keyspace("cluster/server/node");
    const anchor         output = anchor::keyspace("cluster/server/node/output");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server), element("host", server),
                                      merging(repeated_element("route", server), mode), element("id", route), element("port", route), element("method", route), repeated_element("node", server),
                                      element("label", node), merging(repeated_element("output", node), mode), element("id", output), element("port", output)})
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_identity_group(identity_group("routes", server).members({"route"}).field("id")));
    REQUIRE(builder.register_identity_group(identity_group("outputs", node).members({"output"}).field("id")));
    return builder_result_test::built(builder);
}

std::string without(std::string text, const std::string &part)
{
    for(std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at))
        text.erase(at, part.size());
    return text;
}

// Every path of the layers and of the result is relative to `cluster/server`, so an instance reads `[0]/host`.
std::string loaded(merge_mode mode, std::vector<values> layers, const load_options &options = {})
{
    source_stack stack;
    for(values &layer : layers)
    {
        for(auto &[path, text] : layer)
            path.insert(0, path.starts_with('[') ? "cluster/server" : "cluster/server/");
        stack.push_back(source_handle(runtime_source(std::move(layer))));
    }
    const load_result result = load_config(server_space(mode), stack, options);
    return result ? without(outcome(result), "cluster/server") : outcome_with_reason(result);
}

// The upper layer writes into one instance, named by the ordinal and by the key in turn.
void check_both_forms(merge_mode mode, const values &lower, const values &own, const std::vector<std::string> &expected)
{
    const auto check = [&](const std::string &written, const std::string &shown, const load_options &options)
    {
        values      upper = own;
        std::string all   = "loaded";
        for(auto &[path, text] : upper)
            path.insert(0, written);
        for(const std::string &each : expected)
            all += " " + shown + each;
        CAPTURE(mode, written);
        CHECK(loaded(mode, {lower, upper}, options) == all);
    };
    check("[0]/", "[0]/", {});
    check("a/", "/", {.selection = "a"});
}

const values x_80{{"route[0]/id", "x"}, {"route[0]/port", "80"}};

}

// docs/keyed-composition.md: an element comes whole from one side, and inherited elements stand before those of the instance.
TEST_CASE("every instance named by ordinal inherits the routes that it does not give itself", "[schema][ordinal][keyed]")
{
    for(const merge_mode mode : modes)
        CHECK(loaded(mode, {{{"route[0]/id", "x"}, {"route[0]/port", "80"}, {"[0]/route[0]/id", "y"}, {"[1]/host", "i"}}}) ==
              "loaded [0]/route[0]/id=x [0]/route[0]/port=80 [0]/route[1]/id=y [1]/host=i [1]/route[0]/id=x [1]/route[0]/port=80");
}

TEST_CASE("a route of an instance replaces the inherited one with its identifier whole", "[schema][ordinal][keyed]")
{
    CHECK(loaded(merge_mode::replace_by_key, {{{"route[0]/id", "x"}, {"route[0]/port", "80"}, {"[0]/route[0]/id", "x"}, {"[0]/route[0]/method", "get"}, {"[1]/host", "i"}}}) ==
          "loaded [0]/route[0]/id=x [0]/route[0]/method=get [1]/host=i [1]/route[0]/id=x [1]/route[0]/port=80");
}

TEST_CASE("unite refuses an identifier that an instance named by ordinal gives and inherits", "[schema][ordinal][keyed]")
{
    CHECK(loaded(merge_mode::unite, {{{"route[0]/id", "x"}, {"[0]/route[0]/id", "x"}}}) ==
          "layering_violation: keyed collection 'cluster/server/route': identifier 'id'='x' is given by an instance and by content that names no instance in 'stack[0]'; "
          "unite admits an identifier once");
    CHECK(loaded(merge_mode::unite, {x_80, {{"[0]/route[0]/id", "x"}}}).find("'id'='x' is introduced at two layers ('stack[0]' and 'stack[1]')") != std::string::npos);
}

TEST_CASE("a route of a higher layer that names no instance replaces the one with its identifier in each", "[schema][ordinal][keyed]")
{
    CHECK(loaded(merge_mode::replace_by_key, {{{"[0]/route[0]/id", "x"}, {"[0]/route[0]/method", "get"}, {"[1]/route[0]/id", "y"}}, x_80}) ==
          "loaded [0]/route[0]/id=x [0]/route[0]/port=80 [1]/route[0]/id=y [1]/route[1]/id=x [1]/route[1]/port=80");
}

TEST_CASE("without content that names no instance the routes of each merge layer by layer", "[schema][ordinal][keyed]")
{
    const std::string both = "loaded [0]/route[0]/id=x [0]/route[1]/id=y [1]/route[0]/id=x";
    for(const merge_mode mode : modes)
        CHECK(loaded(mode, {{{"[0]/route[0]/id", "x"}, {"[1]/route[0]/id", "x"}}, {{"[0]/route[0]/id", "y"}}}) == both);
}

TEST_CASE("an inherited route needs its identifier", "[schema][ordinal][keyed]")
{
    for(const merge_mode mode : modes)
        CHECK(loaded(mode, {{{"route[0]/port", "80"}, {"[0]/route[0]/id", "y"}}}).starts_with("schema_violation: keyed collection 'cluster/server/route' has an instance with no 'id' identifier"));
}

// docs/keyed-composition.md, "Primary-keyed containers without a merge mode": a plain field replaces the node with its outputs, an
// output joins those of the node.
TEST_CASE("a node of an instance replaces the inherited one with its outputs", "[schema][ordinal][keyed]")
{
    for(const merge_mode mode : modes)
        CHECK(loaded(mode, {{{"node[0]/label", "L"}, {"node[0]/output[0]/id", "o"}, {"[0]/node[0]/label", "N"}, {"[1]/node[0]/output[0]/id", "p"}}}) ==
              "loaded [0]/node[0]/label=N [1]/node[0]/label=L [1]/node[0]/output[0]/id=o [1]/node[0]/output[1]/id=p");
}

TEST_CASE("an instance named by ordinal inherits the routes that one named by its key does", "[schema][ordinal][keyed]")
{
    for(const merge_mode mode : modes)
    {
        check_both_forms(mode, x_80, {{"route[0]/id", "y"}}, {"route[0]/id=x", "route[0]/port=80", "route[1]/id=y"});
        check_both_forms(mode, x_80, {{"route[4]/id", "y"}, {"host", "h"}}, {"host=h", "route[0]/id=x", "route[0]/port=80", "route[1]/id=y"});
        check_both_forms(mode, x_80, {{"host", "h"}}, {"host=h", "route[0]/id=x", "route[0]/port=80"});
    }
    check_both_forms(merge_mode::replace_by_key, x_80, {{"route[0]/id", "x"}, {"route[0]/method", "get"}}, {"route[0]/id=x", "route[0]/method=get"});
}
