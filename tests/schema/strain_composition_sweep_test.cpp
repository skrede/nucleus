#include "argv/plain_ordinal_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/env/env_source.h"
#include "nucleus/env/env_emitter.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <sstream>
#include <utility>

using namespace nucleus;
using namespace nucleus::plain_ordinal_test;

namespace {

constexpr strain_scope_policy freezing[]  = {strain_scope_policy::file_level, strain_scope_policy::space_open_container_closed};
constexpr merge_mode          by_ordinal  = merge_mode::replace_by_ordinal;
constexpr merge_mode          by_key      = merge_mode::replace_by_key;
constexpr merge_mode          key_modes[] = {merge_mode::unite, by_key};

const load_options selecting_a{.selection = "a"};

// cluster / server (keyed by name) / {host, user (unique), link (names a route), tag[], node[] / {label, tag[], hop[] / {via, port}, output[] / name},
//                                     route[] / {id, port, method, hop[] / via}}; `mode` merges output by name and route by id
config_space sweep_space(merge_mode mode)
{
    const anchor         server = anchor::keyspace("cluster/server");
    const anchor         node   = anchor::keyspace("cluster/server/node");
    const anchor         hop    = anchor::keyspace("cluster/server/node/hop");
    const anchor         route  = anchor::keyspace("cluster/server/route");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server), element("host", server),
                                      unique_element("user", server), repeated_element("tag", server), repeated_element("node", server), element("label", node), repeated_element("tag", node),
                                      repeated_element("hop", node), element("via", hop), element("port", hop), merging(repeated_element("output", node), mode),
                                      element("name", anchor::keyspace("cluster/server/node/output")), merging(repeated_element("route", server), mode), element("id", route),
                                      element("port", route), element("method", route), repeated_element("hop", route), element("via", anchor::keyspace("cluster/server/route/hop"))})
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_identity_group(identity_group("routes", server).members({"route"}).field("id")));
    REQUIRE(builder.register_identity_group(identity_group("outputs", node).members({"output"}).field("name")));
    REQUIRE(builder.register_element(keyref_element("link", server, "routes")));
    return builder_result_test::built(builder);
}

source_handle servers(values content)
{
    for(auto &[path, text] : content)
        path.insert(0, path.starts_with('[') ? "server" : "server/");
    return runtime_layer(std::move(content));
}

source_handle document(const std::string &content)
{
    return source_handle(xml_source::from(xml_source_options::of_string("<cluster>" + content + "</cluster>")));
}

source_handle env_artifact(const config &loaded)
{
    const auto rendered = env::render_document(loaded);
    REQUIRE(rendered);
    std::istringstream lines(*rendered);
    values             content;
    for(std::string line; std::getline(lines, line);)
        content.emplace_back(line.substr(0, line.find('=')), line.substr(line.find('=') + 1));
    return source_handle(env_source(std::move(content)));
}

}

TEST_CASE("a flat route replaces the selected instance's one together with the override and the hops below it", "[schema][strain][sweep]")
{
    const std::string route = "<route><id>x</id><method>get</method><hop><via>p</via></hop><hop><via>q</via></hop></route>";
    const auto        base  = [&route]
    { return document("<server name=\"a\">" + route + "</server>"); };
    const auto override = []
    { return argv_layer({"--cluster-server-route-0-method=patch"}); };
    CHECK(loaded(sweep_space(by_key), selecting_a, base(), override()) ==
          "loaded name=a route[0]/hop[0]/via=p route[0]/hop[1]/via=q route[0]/id=x route[0]/method=patch");
    CHECK(loaded(sweep_space(by_key), selecting_a, base(), override(), servers({{"route[0]/id", "x"}})) == "loaded name=a route[0]/id=x");
}

TEST_CASE("an instance that the scope policy keeps out replaces neither fields nor collections nor lists", "[schema][strain][sweep]")
{
    const values lower{{"a/node[0]/label", "L"}, {"a/node[0]/output[0]/name", "p"}, {"a/node[0]/output[1]/name", "q"}, {"a/node[0]/tag", "t"}, {"a/node[0]/tag", "u"}};
    const values upper{{"a/node[0]/label", "N"}, {"a/node[0]/output[0]/name", "r"}, {"a/node[0]/tag", "v"}};
    for(const merge_mode mode : key_modes)
    {
        for(const strain_scope_policy scope : freezing)
            CHECK(loaded(sweep_space(mode), {.selection = "a", .scope = scope}, servers(lower), servers(upper)) ==
                  "loaded node[0]/label=L node[0]/output[0]/name=p node[0]/output[1]/name=q node[0]/tag[0]=t node[0]/tag[1]=u");
        CHECK(loaded(sweep_space(mode), {.selection = "a", .scope = until_next}, servers(lower), servers(upper)) ==
              "loaded node[0]/label=N node[0]/output[0]/name=r node[0]/tag[0]=v");
    }
}

// docs/cli-grammar.md: the artifact restates the key and replays over the same base with the same selection.
TEST_CASE("the environment artifact of a selected instance replays over its base", "[schema][strain][sweep]")
{
    const values       lower{{"a/name", "a"}, {"a/host", "h"}, {"a/tag", "t"}, {"a/node[0]/label", "L"}, {"a/route[0]/id", "x"}, {"a/route[0]/method", "get"}, {"a/route[1]/id", "y"}, {"b/name", "b"}};
    const values       upper{{"node[0]/label", "N"}, {"node[0]/hop[0]/via", "v"}, {"route[0]/id", "x"}, {"route[0]/port", "9"}, {"route[1]/id", "z"}};
    const std::string  expected = "loaded host=h name=a node[0]/hop[0]/via=v node[0]/label=N route[0]/id=x route[0]/port=9 route[1]/id=y route[2]/id=z tag[0]=t";
    const config_space space    = sweep_space(by_key);
    source_stack       stack;
    stack.push_back(servers(lower));
    stack.push_back(servers(upper));
    const load_result original = load_config(space, stack, selecting_a);
    REQUIRE(original);
    CHECK(loaded(space, selecting_a, servers(lower), servers(upper)) == expected);
    CHECK(loaded(space, selecting_a, servers(lower), env_artifact(*original)) == expected);
}

// docs/keyref.md: a reference inside an instance finds its target in the namespace of that instance.
TEST_CASE("a keyref of the selected instance finds the routes that the instance loads and no others", "[schema][strain][sweep]")
{
    const std::string inherited = "<server><route><id>x</id></route></server>";
    CHECK(loaded(sweep_space(by_key), selecting_a, document(inherited + "<server name=\"a\"><link>x</link><route><id>y</id></route></server>")) ==
          "loaded link=x name=a route[0]/id=x route[1]/id=y");
    CHECK(loaded(sweep_space(by_ordinal), selecting_a, document(inherited + "<server name=\"a\"><link>x</link><route><port>1</port></route></server>"))
                  .find("keyref 'cluster/server/link'='x' matches no identifier") != std::string::npos);
}

TEST_CASE("two repeated levels close up together and an override counts them as they load", "[schema][strain][sweep]")
{
    const values sparse{{"a/node[1]/hop[2]/via", "v"}};
    CHECK(loaded(sweep_space(by_ordinal), selecting_a, servers(sparse)) == "loaded node[0]/hop[0]/via=v");
    CHECK(loaded(sweep_space(by_ordinal), selecting_a, servers(sparse), argv_layer({"--cluster-server-node-0-hop-0-port=5"})) == "loaded node[0]/hop[0]/port=5 node[0]/hop[0]/via=v");
}

// docs/keyed-composition.md: only a container that the selected instance writes into closes up.
TEST_CASE("a container that the selected instance only inherits keeps its gaps", "[schema][strain][sweep]")
{
    CHECK(loaded(sweep_space(by_ordinal), selecting_a, servers({{"a/host", "h"}, {"node[3]/label", "L"}, {"tag[3]", "t"}})) == "loaded host=h node[3]/label=L tag[0]=t");
    CHECK(loaded(sweep_space(by_ordinal), selecting_a, servers({{"a/node[5]/label", "M"}, {"node[3]/label", "L"}})) == "loaded node[0]/label=L node[1]/label=M");
}

TEST_CASE("an instance named by ordinal merges an inherited collection and list with its own, without gaps", "[schema][ordinal][sweep]")
{
    for(const merge_mode mode : key_modes)
        CHECK(loaded(sweep_space(mode), {}, servers({{"route[2]/id", "x"}, {"tag[2]", "p"}, {"tag[4]", "q"}, {"[0]/route[3]/id", "y"}, {"[0]/tag[7]", "r"}, {"[1]/host", "h"}})) ==
              "loaded server[0]/route[0]/id=x server[0]/route[1]/id=y server[0]/tag[0]=p server[0]/tag[1]=q server[0]/tag[2]=r "
              "server[1]/host=h server[1]/route[0]/id=x server[1]/tag[0]=p server[1]/tag[1]=q");
}

TEST_CASE("an element whose identifier the scope policy keeps out is refused for the missing one", "[schema][strain][sweep]")
{
    const auto two_forms = [](merge_mode mode, strain_scope_policy scope)
    { return loaded(sweep_space(mode), {.selection = "a", .scope = scope}, servers({{"a/host", "h"}}), servers({{"a/route[0]/id", "x"}, {"route[0]/method", "g"}})); };
    for(const merge_mode mode : key_modes)
    {
        CHECK(two_forms(mode, until_next) == "loaded host=h route[0]/id=x route[0]/method=g");
        for(const strain_scope_policy scope : freezing)
            CHECK(two_forms(mode, scope).starts_with("schema_violation: keyed collection 'cluster/server/route' has an instance with no 'id' identifier"));
    }
}

TEST_CASE("a unique field that reads an element given in two forms is compared by what its instance loads", "[schema][strain][unique][sweep]")
{
    const auto beside = [](const std::string &selection, const std::string &user)
    {
        return loaded(sweep_space(by_key), {.selection = selection},
                      servers({{"a/route[0]/id", "x"}, {"b/route[0]/id", "z"}, {"route[0]/port", "7"}, {"a/user", "${rel:route[0]/port}"}, {"b/user", user}}));
    };
    CHECK(beside("a", "8") == "loaded route[0]/id=x route[0]/port=7 user=7");
    CHECK(beside("b", "8") == "loaded route[0]/id=z route[0]/port=7 user=8");
    for(const std::string selection : {"a", "b"})
        CHECK(beside(selection, "7").find("unique field 'user' in container 'cluster/server' has duplicate value '7'") != std::string::npos);
}
