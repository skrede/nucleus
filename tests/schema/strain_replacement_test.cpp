#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/strain_scope.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/env/env_source.h"

#include "nucleus/argv/argv_source.h"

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

constexpr strain_scope_policy space_open = strain_scope_policy::space_open_container_closed;
constexpr strain_scope_policy until_next = strain_scope_policy::container_open_until_next_strain;
constexpr strain_scope_policy policies[] = {strain_scope_policy::file_level, space_open, until_next};

const values two_routes{{"a/name", "a"}, {"a/route[0]/port", "80"}, {"a/route[0]/method", "get"}, {"a/route[1]/port", "443"}, {"a/route[1]/method", "post"}};

// cluster / server (keyed by name) / {port, tag[], route[] / {port, method, hop[] / {host, ttl}}, node[] / {label, output[] merged by name}}
config_space server_space()
{
    const anchor         server = anchor::keyspace("cluster/server");
    const anchor         route  = anchor::keyspace("cluster/server/route");
    const anchor         hop    = anchor::keyspace("cluster/server/route/hop");
    const anchor         node   = anchor::keyspace("cluster/server/node");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server),
                                      element("port", server), repeated_element("tag", server), repeated_element("route", server), element("port", route), element("method", route),
                                      repeated_element("hop", route), element("host", hop), element("ttl", hop), repeated_element("node", server), element("label", node),
                                      merging(repeated_element("output", node), merge_mode::unite), element("name", anchor::keyspace("cluster/server/node/output"))})
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_identity_group(identity_group("outputs", node).members({"output"}).field("name")));
    return builder_result_test::built(builder);
}

source_handle runtime_layer(values content)
{
    for(auto &[path, text] : content)
        path.insert(0, "cluster/server/");
    return source_handle(runtime_source(std::move(content)));
}

source_handle env_layer(const std::string &path, const std::string &text)
{
    return source_handle(env_source({{"cluster/server/" + path, text}}));
}

source_handle argv_layer(const std::string &flag)
{
    return source_handle(argv_source(std::vector<std::string>{flag}));
}

template<typename... Layers>
std::string loaded(strain_scope_policy scope, Layers... layers)
{
    load_options options;
    options.selection = "a";
    options.scope     = scope;
    source_stack stack;
    (stack.push_back(std::move(layers)), ...);
    const std::string text = outcome_with_reason(load_config(server_space(), stack, options));
    std::string       shown;
    for(std::size_t at = 0; at < text.size(); ++at)
        if(text.substr(at).starts_with("cluster/server/"))
            at += std::string("cluster/server/").size() - 1;
        else
            shown += text[at];
    return shown;
}

const std::string patched_whole = "loaded name=a route[0]/method=patch route[1]/method=post route[1]/port=443";

}

// A layer replaces, whole, the innermost instance it addresses (docs/keyed-composition.md, "Primary-keyed containers without a merge
// mode"), and a flat layer wins by plain precedence under every policy (strain_scope.h).
TEST_CASE("a runtime entry replaces a route of the selected instance whole", "[schema][strain][replacement]")
{
    for(const strain_scope_policy scope : policies)
        CHECK(loaded(scope, runtime_layer(two_routes), runtime_layer({{"route[0]/method", "patch"}})) == patched_whole);
}

TEST_CASE("an env entry replaces a route of the selected instance whole", "[schema][strain][replacement]")
{
    for(const strain_scope_policy scope : policies)
        CHECK(loaded(scope, runtime_layer(two_routes), env_layer("route[0]/method", "patch")) == patched_whole);
}

TEST_CASE("an argv entry with a bracketed ordinal replaces a route of the selected instance whole", "[schema][strain][replacement]")
{
    for(const strain_scope_policy scope : policies)
        CHECK(loaded(scope, runtime_layer(two_routes), argv_layer("--cluster-server-route[0]-method=patch")) == patched_whole);
}

TEST_CASE("an argv entry with a plain ordinal patches one field of a route", "[schema][strain][replacement]")
{
    for(const strain_scope_policy scope : policies)
        CHECK(loaded(scope, runtime_layer(two_routes), argv_layer("--cluster-server-route-0-method=patch")) ==
              "loaded name=a route[0]/method=patch route[0]/port=80 route[1]/method=post route[1]/port=443");
}

TEST_CASE("an entry replaces the innermost instance that it addresses", "[schema][strain][replacement]")
{
    const values nested{{"a/route[0]/port", "80"}, {"a/route[0]/hop[0]/host", "h"}, {"a/route[0]/hop[1]/host", "i"}, {"a/route[0]/hop[1]/ttl", "3"}};
    for(const strain_scope_policy scope : policies)
    {
        CHECK(loaded(scope, runtime_layer(nested), runtime_layer({{"route[0]/hop[1]/host", "n"}})) ==
              "loaded route[0]/hop[0]/host=h route[0]/hop[1]/host=n route[0]/port=80");
        CHECK(loaded(scope, runtime_layer(nested), runtime_layer({{"route[0]/method", "n"}})) == "loaded route[0]/method=n");
    }
}

TEST_CASE("the selected instance replaces a lower route that names no instance whole", "[schema][strain][replacement]")
{
    for(const strain_scope_policy scope : policies)
        CHECK(loaded(scope, runtime_layer({{"route[0]/method", "PUT"}}), runtime_layer({{"a/route[0]/port", "10"}})) == "loaded route[0]/port=10");
}

TEST_CASE("the last write of a layer is the one that a later excluded layer uncovers", "[schema][strain][replacement]")
{
    CHECK(loaded(space_open, runtime_layer({{"a/port", "1"}, {"a/port", "2"}}), runtime_layer({{"a/port", "3"}})) == "loaded port=2");
}

TEST_CASE("replacing an instance replaces the collections merged by key inside it", "[schema][strain][replacement][keyed]")
{
    const values outputs{{"a/node[0]/label", "L"}, {"a/node[0]/output[0]/name", "x"}, {"a/node[0]/output[1]/name", "y"}};
    for(const strain_scope_policy scope : policies)
        CHECK(loaded(scope, runtime_layer(outputs), runtime_layer({{"node[0]/label", "N"}})) == "loaded node[0]/label=N");
}

TEST_CASE("a collection merged by key that lost an instance to a replacement keeps no gap", "[schema][strain][replacement][keyed]")
{
    const values lower{{"a/node[0]/label", "L"}, {"a/node[0]/output[0]/name", "x"}};
    const values upper{{"a/node[0]/label", "N"}, {"a/node[0]/output[0]/name", "y"}};
    CHECK(loaded(until_next, runtime_layer(lower), runtime_layer(upper)) == "loaded node[0]/label=N node[0]/output[0]/name=y");
}

TEST_CASE("the routes of the selected instance close up after a replacement", "[schema][strain][replacement][compaction]")
{
    CHECK(loaded(space_open, runtime_layer({{"a/route[2]/port", "1"}, {"a/route[5]/port", "2"}}), runtime_layer({{"route[5]/method", "n"}})) ==
          "loaded route[0]/port=1 route[1]/method=n");
    CHECK(loaded(space_open, runtime_layer({{"a/route[2]/port", "1"}}), runtime_layer({{"route[2]/method", "n"}})) == "loaded route[0]/method=n");
}

// Surviving instances are re-indexed to contiguous ordinals (docs/keyed-composition.md), whatever kind of content they hold.
TEST_CASE("an instance that holds only a collection merged by key closes up as well", "[schema][strain][replacement][compaction][keyed]")
{
    for(const strain_scope_policy scope : policies)
        CHECK(loaded(scope, runtime_layer({{"a/node[3]/output[0]/name", "x"}})) == "loaded node[0]/output[0]/name=x");
}
