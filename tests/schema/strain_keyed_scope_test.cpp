#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/config_space.h"
#include "nucleus/strain_scope.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/xml/xml_source.h"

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

constexpr strain_scope_policy file_level = strain_scope_policy::file_level;
constexpr strain_scope_policy space_open = strain_scope_policy::space_open_container_closed;
constexpr strain_scope_policy until_next = strain_scope_policy::container_open_until_next_strain;
constexpr strain_scope_policy policies[] = {file_level, space_open, until_next};
constexpr merge_mode          modes[]    = {merge_mode::unite, merge_mode::replace_by_key};
const std::string             below      = "cluster/server/";

// cluster / server (keyed by name) / {port, route[] merged by id / {port, method}, node[] / {label, output[] merged by name}}
config_space server_space(merge_mode mode)
{
    const anchor         server = anchor::keyspace("cluster/server");
    const anchor         route  = anchor::keyspace("cluster/server/route");
    const anchor         node   = anchor::keyspace("cluster/server/node");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server), element("port", server),
                                      merging(repeated_element("route", server), mode), element("id", route), element("port", route), element("method", route), repeated_element("node", server),
                                      element("label", node), merging(repeated_element("output", node), mode), element("name", anchor::keyspace("cluster/server/node/output"))})
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_identity_group(identity_group("routes", server).members({"route"}).field("id")));
    REQUIRE(builder.register_identity_group(identity_group("outputs", node).members({"output"}).field("name")));
    return builder_result_test::built(builder);
}

source_handle flat(values content)
{
    for(auto &[path, text] : content)
        path.insert(0, below);
    return source_handle(runtime_source(std::move(content)));
}

source_handle document(const std::string &servers)
{
    return source_handle(xml_source::from(xml_source_options::of_string("<cluster>" + servers + "</cluster>")));
}

template<typename... Layers>
std::string loaded(merge_mode mode, load_options options, Layers... layers)
{
    if(!options.selection)
        options.selection = "a";
    source_stack stack;
    (stack.push_back(std::move(layers)), ...);
    std::string text = outcome_with_reason(load_config(server_space(mode), stack, options));
    for(std::size_t at = text.find(below); at != std::string::npos; at = text.find(below))
        text.erase(at, below.size());
    return text;
}

bool refused(const std::string &outcome, const std::string &reason)
{
    INFO(outcome);
    CHECK(outcome.find(reason) != std::string::npos);
    return !outcome.starts_with("loaded");
}

const std::string route_a = "<server name=\"a\"><route><id>a</id><port>80</port><method>get</method></route></server>";
const values      node_l{{"a/node[0]/label", "L"}, {"a/node[0]/output[0]/name", "x"}, {"a/node[0]/output[1]/name", "y"}};

}

// A flat source on the unified path wins by plain precedence under every policy (strain_scope.h), and the collection's mode says
// what that means for an identifier (docs/keyed-composition.md, the table of modes).
TEST_CASE("a flat element replaces the one of the selected instance that has its identifier", "[schema][strain][keyed]")
{
    for(const strain_scope_policy scope : policies)
    {
        CHECK(loaded(merge_mode::replace_by_key, {.scope = scope}, document(route_a), flat({{"route[0]/id", "a"}, {"route[0]/port", "90"}})) == "loaded name=a route[0]/id=a route[0]/port=90");
        CHECK(refused(loaded(merge_mode::unite, {.scope = scope}, document(route_a), flat({{"route[0]/id", "a"}, {"route[0]/port", "90"}})), "'id'='a' is introduced at two layers"));
    }
}

TEST_CASE("a flat element with a new identifier joins those of the selected instance", "[schema][strain][keyed]")
{
    for(const merge_mode mode : modes)
        for(const strain_scope_policy scope : policies)
            CHECK(loaded(mode, {.scope = scope}, document(route_a), flat({{"route[0]/id", "z"}, {"route[0]/port", "90"}})) ==
                  "loaded name=a route[0]/id=a route[0]/method=get route[0]/port=80 route[1]/id=z route[1]/port=90");
}

// docs/api-using.md, the table of scope policies: the two freezing policies end an instance at the layer that defines it.
TEST_CASE("an element that names the instance obeys the scope policy", "[schema][strain][keyed]")
{
    for(const merge_mode mode : modes)
    {
        const auto two_layers = [mode](strain_scope_policy scope)
        { return loaded(mode, {.scope = scope}, flat({{"a/route[0]/id", "x"}, {"b/route[0]/id", "p"}}), flat({{"a/route[0]/id", "y"}})); };
        CHECK(two_layers(file_level) == "loaded route[0]/id=x");
        CHECK(two_layers(space_open) == "loaded route[0]/id=x");
        CHECK(two_layers(until_next) == "loaded route[0]/id=x route[1]/id=y");
    }
}

TEST_CASE("an identifier that the scope policy keeps out does not collide", "[schema][strain][keyed]")
{
    const auto twice = [](strain_scope_policy scope)
    { return loaded(merge_mode::unite, {.scope = scope}, flat({{"a/route[0]/id", "x"}}), flat({{"a/route[0]/id", "x"}})); };
    for(const strain_scope_policy freezing : {file_level, space_open})
        CHECK(twice(freezing) == "loaded route[0]/id=x");
    CHECK(refused(twice(until_next), "'id'='x' is introduced at two layers"));
}

TEST_CASE("a document that extends the instance widely adds its elements", "[schema][strain][keyed]")
{
    load_options options{.scope = space_open};
    options.document_paths = {"base.xml", "top.xml"};
    options.make_document  = [](const std::string &path)
    { return document(path == "base.xml" ? route_a : "<server name=\"a\" extend=\"wide\"><route><id>o</id></route></server>"); };
    CHECK(loaded(merge_mode::unite, options) == "loaded name=a route[0]/id=a route[0]/method=get route[0]/port=80 route[1]/id=o");
}

TEST_CASE("an element beside its enclosing instance merges and a field of that instance replaces both", "[schema][strain][keyed]")
{
    for(const merge_mode mode : modes)
        for(const strain_scope_policy scope : policies)
        {
            CHECK(loaded(mode, {.scope = scope}, flat(node_l), flat({{"node[0]/output[0]/name", "c"}})) ==
                  "loaded node[0]/label=L node[0]/output[0]/name=x node[0]/output[1]/name=y node[0]/output[2]/name=c");
            CHECK(loaded(mode, {.scope = scope}, flat(node_l), flat({{"node[0]/label", "N"}})) == "loaded node[0]/label=N");
            CHECK(loaded(mode, {.scope = scope}, flat(node_l), flat({{"node[0]/label", "N"}, {"node[0]/output[0]/name", "x"}})) == "loaded node[0]/label=N node[0]/output[0]/name=x");
        }
}

TEST_CASE("an identifier that only a replaced instance held is free again", "[schema][strain][keyed]")
{
    const values again{{"a/node[0]/label", "N"}, {"a/node[0]/output[0]/name", "x"}};
    CHECK(loaded(merge_mode::unite, {.scope = until_next}, flat(node_l), flat(again)) == "loaded node[0]/label=N node[0]/output[0]/name=x");
    load_options other{.selection = "b", .scope = until_next};
    CHECK(loaded(merge_mode::unite, other, flat(node_l), flat(again), flat({{"b/port", "1"}})) == "loaded port=1");
}

// An instance inherits what content of its document that names no instance gives, element by element.
TEST_CASE("an anonymous instance supplies whole elements beside those of the named one", "[schema][strain][keyed]")
{
    const std::string anonymous = "<server><route><id>x</id><port>80</port></route></server>";
    for(const strain_scope_policy scope : policies)
    {
        const auto beside = [&](merge_mode mode, const std::string &id)
        { return loaded(mode, {.scope = scope}, document(anonymous + "<server name=\"a\"><route><id>" + id + "</id></route></server>")); };
        for(const merge_mode mode : modes)
            CHECK(beside(mode, "y") == "loaded name=a route[0]/id=x route[0]/port=80 route[1]/id=y");
        CHECK(beside(merge_mode::replace_by_key, "x") == "loaded name=a route[0]/id=x");
        CHECK(refused(beside(merge_mode::unite, "x"), "'id'='x'"));
    }
}

TEST_CASE("one flat layer that gives an element in both forms never makes one element of both", "[schema][strain][keyed]")
{
    const values own{{"a/route/id", "x"}, {"a/route/port", "1"}};
    const auto   beside = [&own](values unnamed)
    {
        unnamed.insert(unnamed.begin(), own.begin(), own.end());
        return loaded(merge_mode::replace_by_key, {}, flat(std::move(unnamed)));
    };
    CHECK(beside({{"route/id", "y"}, {"route/method", "g"}}) == "loaded route[0]/id=x route[0]/port=1 route[1]/id=y route[1]/method=g");
    CHECK(refused(beside({{"route/id", "x"}, {"route/port", "2"}}), "'id'='x' is duplicated within layer"));
    CHECK(refused(loaded(merge_mode::replace_by_key, {}, flat({{"a/route[0]/id", "x"}, {"route[0]/method", "g"}})), "no 'id' identifier"));
}

TEST_CASE("a faulty collection is refused in every instance and before the selection", "[schema][strain][keyed]")
{
    const std::vector<std::pair<values, std::string>> faults{{{{"b/route[0]/id", "x"}, {"b/route[1]/id", "x"}}, "'id'='x' is duplicated within layer"}, {{{"b/route[0]/port", "1"}}, "no 'id' identifier"}};
    for(const merge_mode mode : modes)
        for(auto [content, reason] : faults)
        {
            content.emplace_back("a/port", "1");
            CHECK(refused(loaded(mode, {}, flat(content)), reason));
            CHECK(refused(loaded(mode, {.selection = "unknown"}, flat(content)), reason));
        }
}
