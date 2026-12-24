#include "argv/plain_ordinal_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/env/env_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <algorithm>

using namespace nucleus;
using namespace nucleus::plain_ordinal_test;

namespace {

const values two_nodes{{"server/a/node[0]/port", "1"}, {"server/a/node[1]/port", "2"}, {"server/a/route[0]/id", "x"}, {"server/a/route[1]/id", "y"}};

// cluster / server (keyed by name) / {port, tag[], node[] / {port, tag[], way[] / port}, route[] merged by id / port}
config_space node_space()
{
    const anchor         server = anchor::keyspace("cluster/server");
    const anchor         node   = anchor::keyspace("cluster/server/node");
    const anchor         route  = anchor::keyspace("cluster/server/route");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server), element("port", server),
                                      repeated_element("tag", server), repeated_element("node", server), element("port", node), repeated_element("tag", node), repeated_element("way", node),
                                      element("port", anchor::keyspace("cluster/server/node/way")), merging(repeated_element("route", server), merge_mode::replace_by_key), element("id", route),
                                      element("port", route)})
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_identity_group(identity_group("routes", server).members({"route"}).field("id")));
    return builder_result_test::built(builder);
}

std::string flagged(const std::string &path, const std::string &text)
{
    std::string flag = "--cluster/" + path;
    std::ranges::replace(flag, '/', '-');
    return loaded(node_space(), {.selection = "a"}, runtime_layer(two_nodes), argv_layer({flag + "=" + text}));
}

std::string documented(const std::string &path, const std::string &text)
{
    return loaded(node_space(), {.selection = "a", .document_paths = {"0"}, .make_document = [&](const std::string &)
                                 { return runtime_layer({{"server/a/port", "1"}, {path, text}}); }});
}

// `path` gives one container two ordinals. The load refuses it wherever the entry comes from.
void check_refused(const std::string &path, const std::string &text)
{
    const std::string expected = "schema_violation: schema validation failed:\n  - path 'cluster/" + path + "' is not declared by the schema";
    CAPTURE(path);
    CHECK(loaded(node_space(), {.selection = "a"}, runtime_layer(two_nodes), runtime_layer({{path, text}})).starts_with(expected));
    CHECK(loaded(node_space(), {.selection = "a"}, runtime_layer(two_nodes), source_handle(env_source({{"cluster/" + path, text}}))).starts_with(expected));
    CHECK(flagged(path, text).starts_with(expected));
    CHECK(documented(path, text).starts_with(expected));
}

}

// A digit-led segment is an ordinal only where it immediately follows a repeated container (docs/cli-grammar.md, "Ordinal segment rule").
// `node[0]` names an instance already, so the schema has to declare what follows it.
TEST_CASE("a list below a second ordinal for one container is refused", "[argv][ordinal][leaf_list]")
{
    check_refused("server/node[0]/1/tag[0]", "x");
}

TEST_CASE("a flag with a second ordinal for one container changes no instance", "[argv][ordinal]")
{
    for(const std::string path : {"server/node[1]/1/port", "server/node[7]/3/port", "server/route[1]/1/port"})
        check_refused(path, "9");
}

TEST_CASE("a field below a second ordinal for one container is refused where no layer holds the instance", "[argv][ordinal]")
{
    check_refused("server/node[5]/1/port", "9");
}

TEST_CASE("a second ordinal is refused in either spelling, behind a named server and in a nested container", "[argv][ordinal]")
{
    for(const std::string path : {"server/node/0/1/port", "server/a/node[0]/1/port", "server/node[0]/way[0]/1/port"})
        check_refused(path, "9");
}

TEST_CASE("a digit stays an ordinal behind another container and a key behind the servers", "[argv][ordinal]")
{
    const auto alone = [](const std::string &server, values content)
    { return loaded(node_space(), {.selection = server}, runtime_layer(std::move(content))); };
    CHECK(alone("a", {{"server/a/port", "1"}, {"server/node[0]/way/1/port", "9"}}) == "loaded node[0]/way[1]/port=9 port=1");
    CHECK(alone("1", {{"server/1/node/0/way/1/port", "9"}, {"server/1/route/0/id", "x"}}) == "loaded node[0]/way[0]/port=9 route[0]/id=x");
    CHECK(flagged("server/node[1]/way/0/port", "9").starts_with("schema_violation: argv ordinal 0 for 'cluster/server/node[1]/way' is out of range"));
    CHECK(flagged("server/node/1/port", "9") == "loaded node[0]/port=1 node[1]/port=9 route[0]/id=x route[1]/id=y");
}
