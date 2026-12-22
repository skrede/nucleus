#include "known_failing/load_test_support.h"

#include "nucleus/strain_scope.h"
#include "nucleus/config_space.h"

#include "nucleus/env/env_source.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/argv/argv_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <functional>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using values = std::vector<std::pair<std::string, std::string>>;
using layers = std::vector<values>;

constexpr strain_scope_policy space_open = strain_scope_policy::space_open_container_closed;
constexpr strain_scope_policy until_next = strain_scope_policy::container_open_until_next_strain;
constexpr strain_scope_policy freezing[] = {strain_scope_policy::file_level, space_open};
constexpr strain_scope_policy policies[] = {strain_scope_policy::file_level, space_open, until_next};

const std::string in_both_forms = " twice: through the instance 'a' and without naming it";

config_space server_space()
{
    const anchor server = anchor::keyspace("cluster/server");
    const anchor route  = anchor::keyspace("cluster/server/route");
    return sealed_space({element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server), element("port", server),
                         repeated_element("tag", server), repeated_element("route", server), element("port", route), element("method", route)});
}

values under_server(values content)
{
    for(auto &[path, text] : content)
        path.insert(0, "cluster/server/");
    return content;
}

load_options selecting_a(strain_scope_policy scope)
{
    load_options options;
    options.selection = "a";
    options.scope     = scope;
    return options;
}

std::string stacked(strain_scope_policy scope, const layers &content)
{
    source_stack stack;
    for(const values &layer : content)
        stack.push_back(source_handle(runtime_source(under_server(layer))));
    return outcome_with_reason(load_config(server_space(), stack, selecting_a(scope)));
}

// An env source cannot state the nesting that the schema asks for, so an empty layer below it does.
std::string alone(strain_scope_policy scope, source_handle source)
{
    source_stack stack{runtime_source(values{})};
    stack.push_back(std::move(source));
    return outcome_with_reason(load_config(server_space(), stack, selecting_a(scope)));
}

std::string inherited(strain_scope_policy scope, const std::function<source_handle()> &document)
{
    load_options options   = selecting_a(scope);
    options.document_paths = {"base"};
    options.make_document  = [&document](const std::string &)
    { return document(); };
    return outcome_with_reason(load_config(server_space(), source_stack{}, options));
}

// The content comes once as a document of an inheritance chain and once as a document on the stack, with the anonymous server on
// either side of the named one.
void check_document(const std::string &anonymous, const std::string &named, const std::string &expected)
{
    const std::string first  = "<server>" + anonymous + "</server>";
    const std::string second = "<server name='a'>" + named + "</server>";
    for(const std::string &servers : {first + second, second + first})
        for(const strain_scope_policy scope : policies)
        {
            CAPTURE(servers, scope);
            const auto document = [&servers]
            { return source_handle(xml_source::from(xml_source_options::of_string("<cluster>" + servers + "</cluster>"))); };
            CHECK(inherited(scope, document) == "loaded cluster/server/name=a " + expected);
            CHECK(alone(scope, document()) == "loaded cluster/server/name=a " + expected);
        }
}

// Both halves in one layer: route[0]/port names no instance, and route[0]/method is the instance's own.
const values both_halves{{"route[0]/port", "80"}, {"route[1]/port", "443"}, {"a/route[0]/method", "get"}};

const std::string own_instance = "loaded cluster/server/route[0]/method=get cluster/server/route[1]/port=443";
const std::string one_instance = "loaded cluster/server/route[0]/method=get cluster/server/route[0]/port=80 cluster/server/route[1]/port=443";

}

// Content that names no instance fills in whole instances, never fields within one (docs/api-using.md, the keying model).
TEST_CASE("a route of the named instance replaces the one it would inherit whole", "[schema][strain][inheritance]")
{
    check_document("<route><port>80</port></route><route><port>443</port></route>", "<route><method>get</method></route>",
                   "cluster/server/route[0]/method=get cluster/server/route[1]/port=443");
    check_document("<route><port>80</port></route>", "<route><port>1</port></route>", "cluster/server/route[0]/port=1");
}

TEST_CASE("a leaf list of the named instance replaces the one it would inherit whole", "[schema][strain][inheritance]")
{
    check_document("<tag>x</tag><tag>y</tag>", "<tag>z</tag>", "cluster/server/tag[0]=z");
    check_document("<tag>x</tag><tag>y</tag><port>1</port>", "<port>2</port>", "cluster/server/port=2 cluster/server/tag[0]=x cluster/server/tag[1]=y");
}

TEST_CASE("a source that the document factory makes is a document whatever its type", "[schema][strain][inheritance]")
{
    for(const strain_scope_policy scope : policies)
        CHECK(inherited(scope, []
                        { return source_handle(runtime_source(under_server(both_halves))); }) == own_instance);
}

TEST_CASE("one flat layer that names an instance in both forms supplies one instance", "[schema][strain][inheritance]")
{
    const std::vector<std::string> flags{"--cluster-server-route[0]-port=80", "--cluster-server-route[1]-port=443", "--cluster-server-a-route[0]-method=get"};
    for(const strain_scope_policy scope : policies)
    {
        CHECK(alone(scope, source_handle(runtime_source(under_server(both_halves)))) == one_instance);
        CHECK(alone(scope, source_handle(env_source(under_server(both_halves)))) == one_instance);
        CHECK(alone(scope, source_handle(argv_source(flags))) == one_instance);
    }
}

TEST_CASE("an instance given in both forms replaces the lower one whole, in the part that the scope admits", "[schema][strain][inheritance]")
{
    const values lower{{"a/route[0]/port", "80"}, {"a/route[0]/method", "get"}};
    const layers united{lower, {{"a/route[0]/port", "1"}, {"route[0]/method", "x"}}};
    const layers same_leaf{lower, {{"a/route[0]/port", "1"}, {"route[0]/port", "2"}}};
    CHECK(stacked(until_next, united) == "loaded cluster/server/route[0]/method=x cluster/server/route[0]/port=1");
    for(const strain_scope_policy scope : freezing)
    {
        CHECK(stacked(scope, united) == "loaded cluster/server/route[0]/method=x");
        CHECK(stacked(scope, same_leaf) == "loaded cluster/server/route[0]/port=2");
    }
}

TEST_CASE("one flat layer that gives a leaf of a route in both forms is refused", "[schema][strain][inheritance]")
{
    const std::string refusal = "layering_violation: source 'stack[0]' gives 'cluster/server/route[0]/port'" + in_both_forms;
    for(const strain_scope_policy scope : policies)
    {
        CHECK(stacked(scope, {{{"a/route[0]/port", "1"}, {"route[0]/port", "2"}}}) == refusal);
        CHECK(stacked(scope, {{{"route[0]/port", "1"}, {"a/route[0]/port", "1"}}}) == refusal);
    }
}

TEST_CASE("one flat layer that gives a leaf list in both forms is refused", "[schema][strain][inheritance]")
{
    const std::string refusal = "layering_violation: source 'stack[0]' gives 'cluster/server/tag'" + in_both_forms;
    for(const strain_scope_policy scope : policies)
    {
        CHECK(stacked(scope, {{{"a/tag", "x"}, {"tag", "y"}, {"tag", "z"}}}) == refusal);
        CHECK(stacked(scope, {{{"a/tag[0]", "x"}, {"tag[1]", "y"}}}) == refusal);
    }
}

TEST_CASE("two layers may give a leaf list in different forms, and the higher one wins whole", "[schema][strain][inheritance]")
{
    for(const strain_scope_policy scope : policies)
    {
        CHECK(stacked(scope, {{{"a/tag", "x"}}, {{"tag", "y"}, {"tag", "z"}}}) == "loaded cluster/server/tag[0]=y cluster/server/tag[1]=z");
        CHECK(stacked(scope, {{{"tag", "y"}, {"tag", "z"}}, {{"a/tag", "x"}}}) == "loaded cluster/server/tag[0]=x");
    }
}

TEST_CASE("a plain field given in both forms keeps the value of the instance", "[schema][strain][inheritance]")
{
    for(const strain_scope_policy scope : policies)
    {
        CHECK(stacked(scope, {{{"a/port", "1"}, {"port", "2"}}}) == "loaded cluster/server/port=1");
        CHECK(stacked(scope, {{{"port", "2"}, {"a/port", "1"}}}) == "loaded cluster/server/port=1");
    }
}
