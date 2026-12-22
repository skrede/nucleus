#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/error.h"
#include "nucleus/capability.h"
#include "nucleus/strain_scope.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/config_source.h"
#include "nucleus/config_source/source_handle.h"
#include "nucleus/config_source/inherit_declaration.h"

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using values = std::vector<std::pair<std::string, std::string>>;
using layers = std::vector<values>;

constexpr strain_scope_policy space_open = strain_scope_policy::space_open_container_closed;
constexpr strain_scope_policy until_next = strain_scope_policy::container_open_until_next_strain;
constexpr strain_scope_policy freezing[] = {strain_scope_policy::file_level, space_open};
constexpr strain_scope_policy policies[] = {strain_scope_policy::file_level, space_open, until_next};

config_space server_space(merge_mode routes = merge_mode::unite)
{
    const anchor         server = anchor::keyspace("cluster/server");
    const anchor         node   = anchor::keyspace("cluster/server/node");
    const anchor         route  = anchor::keyspace("cluster/server/route");
    const anchor         link   = anchor::keyspace("cluster/server/node/link");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server),
                                      unique_element("host", server), element("port", server), repeated_element("tag", server), repeated_element("node", server),
                                      element("port", node), merging(repeated_element("route", server), routes), element("id", route),
                                      merging(repeated_element("link", node), routes), element("id", link)})
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_identity_group(identity_group("routes", server).members({"route"}).field("id")));
    REQUIRE(builder.register_identity_group(identity_group("links", node).members({"link"}).field("id")));
    return builder_result_test::built(builder);
}

values under_server(values content)
{
    for(auto &[path, text] : content)
        path.insert(0, "cluster/server/");
    return content;
}

load_options selecting(const std::string &selected, strain_scope_policy scope)
{
    load_options options;
    options.selection = selected;
    options.scope     = scope;
    return options;
}

load_result stacked(const config_space &space, const layers &stack, const load_options &options)
{
    source_stack sources;
    for(const values &layer : stack)
        sources.push_back(source_handle(runtime_source(under_server(layer))));
    return load_config(space, sources, options);
}

// Declares `a` re-opened, which no flat source can.
struct extending_document
{
    runtime_source content;

    static capability_descriptor capabilities() { return runtime_source::capabilities(); }

    config_source_result pull()
    {
        config_source_result pulled = content.pull();
        if(pulled)
            pulled.value().dispositions.push_back({"cluster/server", "a", extend_strength::wide});
        return pulled;
    }
};

load_result inherited(const std::map<std::string, values> &documents, strain_scope_policy scope, const std::string &extending = {})
{
    load_options options = selecting("a", scope);
    for(const auto &[path, _] : documents)
        options.document_paths.push_back(path);
    options.make_document = [&](const std::string &path)
    {
        runtime_source content(under_server(documents.at(path)));
        return path == extending ? source_handle(extending_document{std::move(content)}) : source_handle(std::move(content));
    };
    return load_config(server_space(), source_stack{}, options);
}

void check_refused(const load_result &result, const std::string &fragment)
{
    INFO(outcome_with_reason(result));
    CHECK((!result && result.error().code == errc::layering_violation));
    CHECK((!result && result.error().message.find(fragment) != std::string::npos));
}

void check_reopened(const std::map<std::string, values> &documents)
{
    for(const strain_scope_policy scope : policies)
        check_refused(inherited(documents, scope), "is introduced at multiple layers without an extend disposition");
}

void check_loads(const config_space &space, const layers &stack, const load_options &options, const std::string &loaded)
{
    CAPTURE(options.scope);
    CHECK(outcome(stacked(space, stack, options)) == "loaded" + loaded);
}

}

// The defining layer is the one that first introduced the instance (docs/api-using.md, the table of scope policies).
TEST_CASE("an instance keeps its defining layer when a later layer replaces all it held", "[schema][strain]")
{
    for(const strain_scope_policy scope : freezing)
        check_loads(server_space(), {{{"a/node[0]/port", "1"}}, {{"a/node[0]/port", "2"}}}, selecting("a", scope), " cluster/server/node[0]/port=1");
}

TEST_CASE("an instance keeps its defining layer when a later layer replaces a part of it", "[schema][strain]")
{
    for(const strain_scope_policy scope : freezing)
    {
        check_loads(server_space(), {{{"a/node[0]/port", "1"}, {"a/host", "h"}}, {{"a/node[0]/port", "2"}}}, selecting("a", scope),
                    " cluster/server/host=h cluster/server/node[0]/port=1");
        check_loads(server_space(), {{{"a/port", "1"}}, {{"a/port", "2"}}}, selecting("a", scope), " cluster/server/port=1");
    }
}

// Re-declaring a named instance across an inheritance layer without extend is rejected (docs/api-using.md, the keying model).
TEST_CASE("a derived document that replaces all of an instance re-opens it and needs an extend disposition", "[schema][strain][reopen]")
{
    const std::map<std::string, values> documents{{"1.base", {{"a/node[0]/port", "1"}}}, {"2.derived", {{"a/node[0]/port", "9"}}}};
    check_reopened(documents);
    for(const strain_scope_policy scope : policies)
        CHECK(outcome(inherited(documents, scope, "2.derived")) == "loaded cluster/server/node[0]/port=9");
}

TEST_CASE("a derived document that replaces a part of an instance re-opens it", "[schema][strain][reopen]")
{
    check_reopened({{"1.base", {{"a/node[0]/port", "1"}, {"a/node[1]/port", "3"}}}, {"2.derived", {{"a/node[0]/port", "9"}}}});
}

TEST_CASE("one document and flat layers never re-open an instance", "[schema][strain][reopen]")
{
    CHECK(outcome(inherited({{"1.base", {{"a/node[0]/port", "1"}}}}, space_open)) == "loaded cluster/server/node[0]/port=1");
    check_loads(server_space(), {{{"a/node[0]/port", "1"}}, {{"a/node[0]/port", "9"}}}, selecting("a", until_next), " cluster/server/node[0]/port=9");
}

// The competing layer is the first above the defining one in which another instance gets something new.
TEST_CASE("a layer that adds to another instance closes the open one", "[schema][strain]")
{
    const load_options open = selecting("a", until_next);
    check_loads(server_space(), {{{"a/port", "1"}, {"b/port", "1"}}, {{"b/host", "h"}}, {{"a/port", "2"}}}, open, " cluster/server/port=1");
    check_loads(server_space(), {{{"a/port", "1"}, {"b/route[0]/id", "x"}}, {{"b/route[0]/id", "y"}}, {{"a/port", "2"}}}, open, " cluster/server/port=1");
    check_loads(server_space(), {{{"a/port", "1"}, {"b/tag", "x"}}, {{"b/tag", "y"}, {"b/tag", "z"}}, {{"a/port", "2"}}}, open, " cluster/server/port=1");
    check_loads(server_space(merge_mode::replace_by_key), {{{"a/port", "1"}, {"b/node[0]/link[0]/id", "x"}}, {{"b/node[1]/link[0]/id", "x"}}, {{"a/port", "2"}}}, open,
                " cluster/server/port=1");
}

TEST_CASE("a layer that only replaces in another instance leaves the open one open", "[schema][strain]")
{
    const load_options open = selecting("a", until_next);
    check_loads(server_space(), {{{"a/port", "1"}, {"b/port", "1"}, {"b/node[0]/port", "1"}}, {{"b/node[0]/port", "2"}}, {{"a/port", "3"}}}, open,
                " cluster/server/port=3");
    check_loads(server_space(), {{{"a/port", "1"}, {"b/tag", "x"}}, {{"b/tag[0]", "y"}}, {{"a/port", "2"}}}, open, " cluster/server/port=2");
    const config_space by_key = server_space(merge_mode::replace_by_key);
    check_loads(by_key, {{{"a/port", "1"}, {"b/route[0]/id", "x"}}, {{"b/route[1]/id", "x"}}, {{"a/port", "2"}}}, open, " cluster/server/port=2");
}

TEST_CASE("a replacement above the layer that closes an instance does not open it again", "[schema][strain]")
{
    const layers stack{{{"a/port", "1"}, {"b/port", "1"}}, {{"b/route[0]/id", "x"}, {"a/host", "h"}}, {{"b/route[0]/id", "x"}}};
    check_loads(server_space(merge_mode::replace_by_key), stack, selecting("a", until_next), " cluster/server/port=1");
}

TEST_CASE("a unique value above the layer that defines a replaced instance is not compared", "[schema][strain][unique]")
{
    const layers stack{{{"b/host", "1"}, {"a/node[0]/port", "1"}}, {{"a/node[0]/port", "2"}, {"a/host", "1"}}};
    check_loads(server_space(), stack, selecting("b", space_open), " cluster/server/host=1");
    check_refused(stacked(server_space(), stack, selecting("b", until_next)), "unique field 'host' in container 'cluster/server' has duplicate value '1'");
}
