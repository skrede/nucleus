#include "argv/plain_ordinal_test_support.h"

#include "nucleus/capability.h"

#include "nucleus/env/env_source.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/multispace_argv_source.h"

#include "nucleus/keyspace/provenance.h"

#include "nucleus/config_source/config_source.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <utility>

using namespace nucleus;
using namespace nucleus::plain_ordinal_test;

namespace {

const values two_routes{{"server/a/name", "a"}, {"server/a/route[0]/port", "80"}, {"server/a/route[0]/method", "get"}, {"server/a/route[1]/port", "443"}};
const values two_nodes{{"node[0]/label", "L"}, {"node[0]/port", "1"}, {"node[1]/port", "2"}};
const values two_keyed{{"server/a/name", "a"}, {"server/a/route[0]/id", "x"}, {"server/a/route[0]/method", "get"}, {"server/a/route[1]/id", "y"}};

// A source of the host's own that hands out what an argv source reads.
struct host_flags
{
    argv_source flags;

    static capability_descriptor capabilities() { return argv_source::capabilities(); }

    config_source_result pull() { return flags.pull(); }
};

enum class writer : uint8_t
{
    runtime,
    env,
    host,
    argv,
    multispace,
};

source_handle multispace_layer(const std::string &flag)
{
    multispace_argv_source source({"--main-" + flag});
    source.register_space("main");
    auto view = source.for_space("main");
    REQUIRE(view);
    return source_handle(std::move(view).value());
}

// `cluster/<segments>=text`, where a flag separates the segments by a dash.
source_handle layer_of(writer by, const std::string &path, const std::string &text)
{
    std::string flag = "cluster/" + path + "=" + text;
    for(char &each : flag)
        each = each == '/' ? '-' : each;
    if(by == writer::runtime)
        return runtime_layer({{path, text}});
    if(by == writer::env)
        return source_handle(env_source({{"cluster/" + path, text}}));
    if(by == writer::host)
        return source_handle(host_flags{argv_source(std::vector<std::string>{"--" + flag})});
    return by == writer::argv ? argv_layer({"--" + flag}) : multispace_layer(flag);
}

load_options scoped(strain_scope_policy scope) { return {.scope = scope}; }

}

// Only argv is override-only (docs/cli-grammar.md, "argv is override-only for collections"); any other source replaces the innermost
// instance it addresses whole (docs/keyed-composition.md, "Primary-keyed containers without a merge mode").
TEST_CASE("a plain ordinal from a source other than argv replaces a route of the selected instance whole", "[argv][ordinal]")
{
    for(const strain_scope_policy scope : policies)
        for(const writer by : {writer::runtime, writer::env, writer::host})
        {
            CAPTURE(static_cast<int>(scope), static_cast<int>(by));
            CHECK(loaded(ordinal_space(), scoped(scope), runtime_layer(two_routes), layer_of(by, "server/route/0/method", "patch")) ==
                  "loaded name=a route[0]/method=patch route[1]/port=443");
        }
}

TEST_CASE("a plain ordinal from argv patches one field of a route of the selected instance", "[argv][ordinal]")
{
    for(const strain_scope_policy scope : policies)
        for(const writer by : {writer::argv, writer::multispace})
        {
            CAPTURE(static_cast<int>(scope), static_cast<int>(by));
            CHECK(loaded(ordinal_space(), scoped(scope), runtime_layer(two_routes), layer_of(by, "server/route/0/method", "patch")) ==
                  "loaded name=a route[0]/method=patch route[0]/port=80 route[1]/port=443");
        }
}

TEST_CASE("a plain ordinal from a source other than argv replaces a plain instance whole", "[argv][ordinal]")
{
    for(const writer by : {writer::runtime, writer::env, writer::host})
        CHECK(loaded(ordinal_space(), {}, runtime_layer(two_nodes), layer_of(by, "node/0/port", "9")) == "loaded node[0]/port=9 node[1]/port=2");
}

TEST_CASE("a plain ordinal from argv patches one field of a plain instance", "[argv][ordinal]")
{
    for(const writer by : {writer::argv, writer::multispace})
        CHECK(loaded(ordinal_space(), {}, runtime_layer(two_nodes), layer_of(by, "node/0/port", "9")) == "loaded node[0]/label=L node[0]/port=9 node[1]/port=2");
}

TEST_CASE("a plain ordinal that no layer below holds adds an instance unless argv writes it", "[argv][ordinal]")
{
    const config_space space = ordinal_space();
    CHECK(loaded(space, {}, runtime_layer(two_nodes), layer_of(writer::runtime, "node/7/port", "9")) == "loaded node[0]/label=L node[0]/port=1 node[1]/port=2 node[7]/port=9");
    CHECK(loaded(space, {}, layer_of(writer::runtime, "node/0/port", "9")) == "loaded node[0]/port=9");
    CHECK(loaded(space, {}, runtime_layer(two_routes), layer_of(writer::runtime, "server/route/7/method", "x")) ==
          "loaded name=a route[0]/method=get route[0]/port=80 route[1]/port=443 route[2]/method=x");
    CHECK(loaded(space, {}, runtime_layer(two_nodes), layer_of(writer::argv, "node/7/port", "9")).starts_with("schema_violation: argv ordinal 7 for 'cluster/node' is out of range"));
}

TEST_CASE("a plain ordinal below a named instance obeys the scope policy", "[argv][ordinal]")
{
    const auto over = [](strain_scope_policy scope)
    { return loaded(ordinal_space(), scoped(scope), runtime_layer(two_routes), layer_of(writer::runtime, "server/a/route/0/method", "m")); };
    CHECK(over(strain_scope_policy::space_open_container_closed) == "loaded name=a route[0]/method=get route[0]/port=80 route[1]/port=443");
    CHECK(over(until_next) == "loaded name=a route[0]/method=m route[1]/port=443");
}

// The merge key is required on every element, and one layer uses one form (docs/keyed-composition.md).
TEST_CASE("a plain ordinal from a source other than argv gives an element of a collection merged by key", "[argv][ordinal]")
{
    const config_space space = ordinal_space(merge_mode::replace_by_key);
    const auto         over  = [&](values top)
    { return loaded(space, {}, runtime_layer(two_keyed), runtime_layer(std::move(top))); };
    CHECK(over({{"server/route/0/id", "z"}, {"server/route/0/port", "9"}}) == "loaded name=a route[0]/id=x route[0]/method=get route[1]/id=y route[2]/id=z route[2]/port=9");
    CHECK(over({{"server/route/0/port", "9"}}).starts_with("schema_violation: keyed collection 'cluster/server/route' has an instance with no 'id' identifier"));
    CHECK(over({{"server/route/0/id", "z"}, {"server/route/id", "w"}}).find("in two forms") != std::string::npos);
}

TEST_CASE("the last write of a layer wins between a plain and a bracketed ordinal", "[argv][ordinal]")
{
    CHECK(loaded(ordinal_space(), {}, runtime_layer({{"node/0/port", "9"}, {"node[0]/port", "8"}})) == "loaded node[0]/port=8");
}

TEST_CASE("the origin of a value names the layer that wrote its plain ordinal", "[argv][ordinal]")
{
    const load_result result = load_config(ordinal_space(), source_stack{runtime_layer(two_nodes), layer_of(writer::runtime, "node/0/port", "9")});
    REQUIRE(result);
    const origin *written = result->provenance_of("cluster/node[0]/port");
    REQUIRE(written != nullptr);
    CHECK(written->rank == 1);
    CHECK(result->provenance_of("cluster/node/0/port") == nullptr);
}

TEST_CASE("a plain ordinal above the maximum is refused from every source", "[argv][ordinal]")
{
    for(const writer by : {writer::runtime, writer::env, writer::host, writer::argv})
        CHECK(loaded(ordinal_space(), {}, runtime_layer(two_nodes), layer_of(by, "node/99999999999/port", "9")).starts_with("malformed_source"));
}
