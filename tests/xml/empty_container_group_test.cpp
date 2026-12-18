#include "known_failing/load_test_support.h"
#include "known_failing/document_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/capability.h"
#include "nucleus/config_node.h"
#include "nucleus/config_space.h"

#include "nucleus/xml/xml_source.h"
#include "nucleus/xml/xml_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/constraint_group.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/value.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/config_source.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <utility>
#include <functional>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using groups = std::function<void(config_space_builder &)>;

const anchor below_auth = anchor::keyspace("cluster/server/auth");

// cluster / server (keyed when asked) / {auth / {tls / ca, plain / user, mode}, node[] / {tls / ca, plain / user}}
config_space servers(const groups &extra, bool keyed = false)
{
    config_space_builder builder;
    const anchor         below_node = anchor::keyspace("cluster/server/node");
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), element("auth", anchor::keyspace("cluster/server")),
                                      element("tls", below_auth), element("ca", anchor::keyspace("cluster/server/auth/tls")), element("plain", below_auth),
                                      element("user", anchor::keyspace("cluster/server/auth/plain")), element("mode", below_auth), repeated_element("node", anchor::keyspace("cluster/server")),
                                      element("tls", below_node), element("ca", anchor::keyspace("cluster/server/node/tls")), element("plain", below_node),
                                      element("user", anchor::keyspace("cluster/server/node/plain"))})
        REQUIRE(builder.register_element(each));
    if(keyed)
        REQUIRE(builder.register_element(primary_key_element("name", anchor::keyspace("cluster/server"))));
    extra(builder);
    return builder_result_test::built(builder);
}

groups bounded(group_bound bound, std::size_t count, const anchor &at = below_auth)
{
    return [bound, count, at](config_space_builder &builder)
    {
        exclusion_group group("credentials", at);
        group.members({"tls", "plain"});
        REQUIRE(builder.register_constraint_group(bound == group_bound::exactly ? group.exactly(count) : bound == group_bound::at_least ? group.at_least(count)
                                                                                                                                        : group.at_most(count)));
    };
}

std::string in_server(const std::string &content, const std::string &name = {})
{
    return "<cluster><server" + (name.empty() ? std::string{} : " name=\"" + name + "\"") + ">" + content + "</server></cluster>";
}

struct marking_source
{
    std::vector<std::string> paths;

    capability_descriptor capabilities() const { return {capability::nesting, capability::duplicate_keys, capability::ordering}; }

    config_source_result pull() const
    {
        config_source_batch batch;
        for(const std::string &path : paths)
            batch.entries.push_back(make_entry(path, value::empty_element(), capabilities()));
        return batch;
    }
};

std::string marked(const config_space &space, std::vector<std::string> paths)
{
    return outcome(load_config(space, source_stack{marking_source{std::move(paths)}}));
}

std::string loaded(const config_space &space, const std::string &document, const load_options &options = {})
{
    return outcome(load_document(space, document, options));
}

}

TEST_CASE("an empty container element is present for a constraint group and stores nothing", "[xml][structural][group]")
{
    const config_space exactly_one = servers(bounded(group_bound::exactly, 1));
    for(const std::string tls : {"<tls/>", "<tls></tls>", "<tls> \n </tls>", "<tls><!-- none --></tls>"})
    {
        CAPTURE(tls);
        const load_result result = load_document(exactly_one, in_server("<auth>" + tls + "</auth>"));
        REQUIRE(result);
        CHECK(result->keys().empty());
        CHECK_FALSE(config_node(&result.value(), "cluster/server/auth/tls").exists());
        CHECK(loaded(servers(bounded(group_bound::at_least, 1)), in_server("<auth>" + tls + "</auth>")) == "loaded");
        CHECK(loaded(exactly_one, in_server("<auth>" + tls + "<plain><user>u</user></plain></auth>")) == "schema_violation");
    }
    CHECK(loaded(servers(bounded(group_bound::at_most, 1)), in_server("<auth><tls/><plain><user>u</user></plain></auth>")) == "schema_violation");
    CHECK(loaded(exactly_one, in_server("<auth><tls/><plain/></auth>")) == "schema_violation");
    CHECK(loaded(exactly_one, in_server("<auth/>")) == "schema_violation");
}

TEST_CASE("an empty container element is present for a validator and for a choice", "[xml][structural][group]")
{
    std::int32_t calls = 0;
    const auto   valve = [&calls](config_space_builder &builder)
    {
        REQUIRE(builder.register_constraint_group(validate_group("tls", anchor::keyspace("cluster/server/auth/tls"), [&calls](const config_node &tls) -> expected<void, std::string>
                                                                 { ++calls; return tls.exists() ? expected<void, std::string>{} : nucleus::unexpected(std::string("absent")); })));
    };
    CHECK(loaded(servers(valve), in_server("<auth><tls/></auth>")) == "loaded");
    CHECK(calls == 1);

    const config_space modes = servers([](config_space_builder &builder)
                                       { REQUIRE(builder.register_constraint_group(choice("modes", below_auth).option(all_of({"tls", "mode"})).option(all_of({"plain"})).exactly(1))); });
    CHECK(loaded(modes, in_server("<auth><tls/><mode>m</mode></auth>")) == "loaded cluster/server/auth/mode=m");
    CHECK(loaded(modes, in_server("<auth><plain/></auth>")) == "loaded");
    CHECK(loaded(modes, in_server("<auth><tls/></auth>")) == "schema_violation");
}

TEST_CASE("an empty container element composes across layers like the content it stands for", "[xml][structural][group]")
{
    const config_space flat    = servers(bounded(group_bound::exactly, 1));
    const std::string  plain   = in_server("<auth><plain><user>u</user></plain></auth>");
    const auto         stacked = [&flat](const std::string &below, const std::string &above, const load_options &options = {})
    {
        return outcome(load_config(flat, source_stack{xml_source::from(xml_source_options::of_string(below)), xml_source::from(xml_source_options::of_string(above))}, options));
    };
    CHECK(stacked(plain, in_server("<auth><tls/></auth>")) == "schema_violation");

    const config_space nodes = servers(bounded(group_bound::exactly, 1, anchor::keyspace("cluster/server/node")));
    CHECK(loaded(nodes, in_server("<node><tls/></node><node><plain><user>u</user></plain></node>")) == "loaded cluster/server/node[1]/plain/user=u");
    CHECK(outcome(load_config(nodes, source_stack{xml_source::from(xml_source_options::of_string(in_server("<node><tls><ca>c</ca></tls></node>"))), xml_source::from(xml_source_options::of_string(in_server("<node><plain/></node>")))})) == "loaded");
}

TEST_CASE("an empty container element belongs to its instance", "[xml][structural][group]")
{
    const config_space keyed = servers(bounded(group_bound::exactly, 1), true);
    const std::string  both  = "<cluster><server name=\"a\"><auth><tls/></auth></server><server name=\"b\"><auth><plain><user>u</user></plain></auth></server></cluster>";
    CHECK(loaded(keyed, both, {.selection = "a"}) == "loaded cluster/server/name=a");
    CHECK(loaded(keyed, both, {.selection = "b"}) == "loaded cluster/server/auth/plain/user=u cluster/server/name=b");
    CHECK(loaded(keyed, "<cluster><server><auth><tls/></auth></server><server name=\"a\"/></cluster>", {.selection = "a"}) == "loaded cluster/server/name=a");
    CHECK(loaded(keyed, "<cluster><server><auth><tls/></auth></server><server name=\"a\"><auth><plain><user>u</user></plain></auth></server></cluster>", {.selection = "a"}) ==
          "schema_violation");
}

TEST_CASE("an empty container element is seen by no other check and is not emitted", "[xml][structural][group]")
{
    const config_space space  = servers(bounded(group_bound::exactly, 1));
    const load_result  result = load_document(space, in_server("<auth><tls/><mode>${rel:tls ?? none}</mode></auth>"));
    REQUIRE(result);
    CHECK(outcome(result) == "loaded cluster/server/auth/mode=none");

    const auto rendered = xml::render_document(result.value(), space);
    REQUIRE(rendered);
    CHECK(rendered.value().find("tls") == std::string::npos);
    CHECK(loaded(space, rendered.value()) == "schema_violation");

    const config_space logins = servers([](config_space_builder &builder)
                                        { REQUIRE(builder.register_element(unique_element("login", anchor::keyspace("cluster/server")))); }, true);
    const std::string  login  = "<auth><tls/></auth><login>${rel:auth/tls ?? rel:name}</login>";
    CHECK(loaded(logins, "<cluster><server name=\"a\">" + login + "</server><server name=\"b\">" + login + "</server></cluster>", {.selection = "a"}) ==
          "loaded cluster/server/login=a cluster/server/name=a");
    const std::string inherited = "<cluster><server><auth><tls/></auth></server><server name=\"a\"><login>v</login></server><server name=\"b\"><login>${rel:auth/tls ?? v}</login></server></cluster>";
    CHECK(loaded(logins, inherited, {.selection = "a"}) == "layering_violation");

    const config_space hosts = servers([](config_space_builder &builder)
                                       { REQUIRE(builder.register_element(required_element("h", anchor::keyspace("cluster/server/node")))); });
    CHECK(loaded(hosts, in_server("<node><tls/></node>")) == "loaded");
    CHECK(loaded(hosts, in_server("<node><tls/></node><node><h>1</h></node>")) == "loaded cluster/server/node[1]/h=1");
    CHECK(loaded(hosts, in_server("<node><tls><ca>c</ca></tls></node>")) == "schema_violation");
}

TEST_CASE("a source of its own reports an empty container element as an empty element value", "[xml][structural][group]")
{
    const config_space space = servers(bounded(group_bound::exactly, 1));
    CHECK(marked(space, {"cluster/server/auth/tls"}) == "loaded");
    CHECK(marked(space, {"cluster/server/auth/tls", "cluster/server/auth/plain"}) == "schema_violation");
    CHECK(marked(space, {"cluster/server/auth/tls", "cluster/server/auth/mode"}) == "loaded cluster/server/auth/mode=");
    CHECK(marked(space, {"cluster/server/auth/tls", "cluster/server/auth/plain/x"}) == "schema_violation");
    CHECK(marked(servers(bounded(group_bound::exactly, 1, anchor::keyspace("cluster/server/node"))), {"cluster/server/node[0]"}) == "loaded");
    CHECK(marked(servers([](config_space_builder &) {}, true), {"cluster/server"}) == "loaded");
    CHECK(outcome(load_values(space, {{"cluster/server/auth/tls", ""}})) == "schema_violation");
}
