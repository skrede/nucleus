#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/config_space.h"
#include "nucleus/strain_scope.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"
#include "nucleus/schema/constraint_group.h"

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

constexpr strain_scope_policy until_next = strain_scope_policy::container_open_until_next_strain;
constexpr strain_scope_policy freezing[] = {strain_scope_policy::file_level, strain_scope_policy::space_open_container_closed};
constexpr strain_scope_policy policies[] = {strain_scope_policy::file_level, strain_scope_policy::space_open_container_closed, until_next};
constexpr merge_mode          modes[]    = {merge_mode::unite, merge_mode::replace_by_key};
const std::string             below      = "cluster/server/";

// cluster / server (keyed by name) / {port, route[] merged by id / {port or socket, method, tag[]}}
config_space server_space(merge_mode mode)
{
    const anchor         server = anchor::keyspace("cluster/server");
    const anchor         route  = anchor::keyspace("cluster/server/route");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server), element("port", server),
                                      merging(repeated_element("route", server), mode), element("id", route), element("port", route), element("socket", route), element("method", route),
                                      repeated_element("tag", route)})
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_identity_group(identity_group("routes", server).members({"route"}).field("id")));
    REQUIRE(builder.register_constraint_group(exclusion_group("endpoint", route).members({"port", "socket"}).at_most(1)));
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
std::string loaded(merge_mode mode, strain_scope_policy scope, const std::string &selection, Layers... layers)
{
    source_stack stack;
    (stack.push_back(std::move(layers)), ...);
    std::string text = outcome_with_reason(load_config(server_space(mode), stack, {.selection = selection, .scope = scope}));
    for(std::size_t at = text.find(below); at != std::string::npos; at = text.find(below))
        text.erase(at, below.size());
    return text;
}

std::string route(const std::string &id, const std::string &fields = "")
{
    return "<route><id>" + id + "</id>" + fields + "</route>";
}

// One document, with the anonymous server on either side of the named one.
void check_document(merge_mode mode, const std::string &anonymous, const std::string &named, const std::string &expected)
{
    const std::string first  = "<server>" + anonymous + "</server>";
    const std::string second = "<server name=\"a\">" + named + "</server>";
    for(const std::string &servers : {first + second, second + first})
        for(const strain_scope_policy scope : policies)
        {
            CAPTURE(servers, scope);
            CHECK(loaded(mode, scope, "a", document(servers)) == "loaded name=a " + expected);
        }
}

void check_flat(const values &content, const std::string &expected, const std::string &selection = "a")
{
    for(const merge_mode mode : modes)
        for(const strain_scope_policy scope : policies)
        {
            CAPTURE(mode, scope);
            CHECK(loaded(mode, scope, selection, flat(content)) == expected);
        }
}

std::string given_twice(const std::string &leaf)
{
    return "layering_violation: source 'stack[0]' gives '" + leaf + "' twice: through the instance 'a' and without naming it";
}

const std::string x_80 = route("x", "<port>80</port>");

}

// docs/api-using.md, the keying model: named instances inherit what an anonymous one supplies. docs/keyed-composition.md: an
// element comes whole from one side.
TEST_CASE("a named instance inherits the routes that it does not give itself", "[schema][strain][keyed]")
{
    for(const merge_mode mode : modes)
    {
        check_document(mode, x_80, route("y"), "route[0]/id=x route[0]/port=80 route[1]/id=y");
        check_document(mode, x_80 + route("z", "<port>90</port>"), route("y", "<port>81</port>"),
                       "route[0]/id=x route[0]/port=80 route[1]/id=z route[1]/port=90 route[2]/id=y route[2]/port=81");
        check_document(mode, x_80, "<port>1</port>", "port=1 route[0]/id=x route[0]/port=80");
        check_document(mode, x_80, route("y", "<socket>s</socket>"), "route[0]/id=x route[0]/port=80 route[1]/id=y route[1]/socket=s");
    }
}

TEST_CASE("a route of the named instance replaces the inherited one with its identifier whole", "[schema][strain][keyed]")
{
    check_document(merge_mode::replace_by_key, x_80, route("y") + route("x"), "route[0]/id=x route[1]/id=y");
}

TEST_CASE("unite refuses an identifier that an instance gives and inherits", "[schema][strain][keyed]")
{
    const std::string servers = "<server>" + x_80 + "</server><server name=\"a\">" + route("x") + "</server>";
    for(const strain_scope_policy scope : policies)
        CHECK(loaded(merge_mode::unite, scope, "a", document(servers)) ==
              "layering_violation: keyed collection 'route': identifier 'id'='x' is given by an instance and by content that names no instance in 'stack[0]'; "
              "unite admits an identifier once");
}

TEST_CASE("unite names both documents that introduce an identifier", "[schema][strain][keyed]")
{
    for(const strain_scope_policy scope : policies)
        CHECK(loaded(merge_mode::unite, scope, "a", document("<server>" + x_80 + "</server>"), document("<server name=\"a\">" + route("x") + "</server>"))
                      .find("'id'='x' is introduced at two layers ('stack[0]' and 'stack[1]')") != std::string::npos);
}

TEST_CASE("one flat layer that gives an element in both forms supplies one element", "[schema][strain][keyed]")
{
    const std::string whole = "loaded route[0]/id=x route[0]/method=g route[0]/port=1";
    check_flat({{"a/route[0]/id", "x"}, {"a/route[0]/port", "1"}, {"route[0]/method", "g"}}, whole);
    check_flat({{"route[0]/method", "g"}, {"a/route[0]/id", "x"}, {"a/route[0]/port", "1"}}, whole);
    check_flat({{"a/route[0]/port", "1"}, {"route[0]/id", "x"}, {"route[0]/method", "g"}}, whole);
    check_flat({{"a/route[0]/id", "x"}, {"route[1]/id", "y"}, {"a/route[1]/port", "2"}}, "loaded route[0]/id=x route[1]/id=y route[1]/port=2");
}

TEST_CASE("one flat layer that gives a leaf of an element in both forms is refused", "[schema][strain][keyed]")
{
    const values own{{"a/route[0]/id", "x"}, {"a/route[0]/port", "1"}, {"a/route[0]/tag[0]", "p"}};
    for(const auto &[path, leaf] : values{{"route[0]/port", "route[0]/port"}, {"route[0]/id", "route[0]/id"}, {"route[0]/tag[0]", "route[0]/tag"}, {"route[0]/tag[1]", "route[0]/tag"}})
    {
        values content = own;
        content.emplace_back(path, "2");
        check_flat(content, given_twice(leaf));
    }
    check_flat({{"a/route/id", "x"}, {"a/route/port", "1"}, {"route/id", "y"}, {"route/method", "g"}}, given_twice("route[0]/id"));
}

TEST_CASE("the scope policy takes the named part out of an element that a later layer gives in both forms", "[schema][strain][keyed]")
{
    const auto beside = [](strain_scope_policy scope)
    { return loaded(merge_mode::unite, scope, "a", flat({{"a/route[0]/id", "w"}}), flat({{"a/route[0]/port", "1"}, {"route[0]/id", "x"}, {"route[0]/method", "g"}})); };
    CHECK(beside(until_next) == "loaded route[0]/id=w route[1]/id=x route[1]/method=g route[1]/port=1");
    for(const strain_scope_policy scope : freezing)
        CHECK(beside(scope) == "loaded route[0]/id=w route[1]/id=x route[1]/method=g");
}

TEST_CASE("only the other form of the same flat layer supplies a missing identifier", "[schema][strain][keyed]")
{
    const values unidentified{{"a/route[0]/port", "1"}, {"b/port", "2"}};
    const auto   refused = [](auto... layers)
    { return loaded(merge_mode::unite, until_next, "b", std::move(layers)...).starts_with("schema_violation: keyed collection 'route' has an instance with no 'id' identifier"); };
    CHECK(refused(flat(unidentified)));
    CHECK(refused(flat({{"route[0]/id", "x"}}), flat(unidentified)));
    CHECK(refused(document("<server><route><id>x</id></route></server><server name=\"a\"><route><port>1</port></route></server><server name=\"b\"/>")));
    check_flat({{"a/route[0]/port", "1"}, {"b/port", "2"}, {"route[0]/id", "x"}}, "loaded port=2 route[0]/id=x", "b");
    const values repeated{{"a/route[0]/port", "1"}, {"a/route[1]/id", "x"}, {"b/port", "2"}, {"route[0]/id", "x"}};
    CHECK(loaded(merge_mode::unite, until_next, "b", flat(repeated)).find("'id'='x' is duplicated within layer 'stack[0]'") != std::string::npos);
}
