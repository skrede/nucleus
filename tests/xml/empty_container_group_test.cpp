#include "xml/empty_container_support.h"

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

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/value.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/config_source.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;
using namespace nucleus::empty_container_test;

namespace {

const std::string both_active = refused_group("cluster/server/auth", "exactly", 2, "'tls', 'plain'");
const std::string none_active = refused_group("cluster/server/auth", "exactly", 0, "none");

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
    return outcome_with_reason(load_config(space, source_stack{marking_source{std::move(paths)}}));
}

std::string loaded(const config_space &space, const std::string &document, const load_options &options = {})
{
    return outcome_with_reason(load_document(space, document, options));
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
        CHECK(loaded(exactly_one, in_server("<auth>" + tls + "<plain><user>u</user></plain></auth>")) == both_active);
    }
    CHECK(loaded(servers(bounded(group_bound::at_most, 1)), in_server("<auth><tls/><plain><user>u</user></plain></auth>")) ==
          refused_group("cluster/server/auth", "at most", 2, "'tls', 'plain'"));
    CHECK(loaded(exactly_one, in_server("<auth><tls/><plain/></auth>")) == both_active);
    CHECK(loaded(exactly_one, in_server("<auth/>")) == none_active);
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
    CHECK(loaded(modes, in_server("<auth><tls/></auth>")) ==
          refused("constraint group 'modes': bundle {tls, mode} in 'cluster/server/auth' is partially present (1 of 2) -- an all_of bundle is all-or-none\n  - "
                  "constraint group 'modes' on 'cluster/server/auth' requires exactly 1 active member(s) but 0 are active: none"));
}

TEST_CASE("an empty container element belongs to its instance", "[xml][structural][group]")
{
    const config_space keyed = servers(bounded(group_bound::exactly, 1), true);
    const std::string  both  = "<cluster><server name=\"a\"><auth><tls/></auth></server><server name=\"b\"><auth><plain><user>u</user></plain></auth></server></cluster>";
    CHECK(loaded(keyed, both, {.selection = "a"}) == "loaded cluster/server/name=a");
    CHECK(loaded(keyed, both, {.selection = "b"}) == "loaded cluster/server/auth/plain/user=u cluster/server/name=b");
    CHECK(loaded(keyed, "<cluster><server><auth><tls/></auth></server><server name=\"a\"/></cluster>", {.selection = "a"}) == "loaded cluster/server/name=a");
    CHECK(loaded(keyed, "<cluster><server><auth><tls/></auth></server><server name=\"a\"><auth><plain><user>u</user></plain></auth></server></cluster>", {.selection = "a"}) ==
          both_active);
}

TEST_CASE("an empty container element is seen by constraint groups and the check for required fields alone and is not emitted", "[xml][structural][group]")
{
    const config_space space  = servers(bounded(group_bound::exactly, 1));
    const load_result  result = load_document(space, in_server("<auth><tls/><mode>${rel:tls ?? none}</mode></auth>"));
    REQUIRE(result);
    CHECK(outcome(result) == "loaded cluster/server/auth/mode=none");

    const auto rendered = xml::render_document(result.value(), space);
    REQUIRE(rendered);
    CHECK(rendered.value().find("tls") == std::string::npos);
    CHECK(loaded(space, rendered.value()) == none_active);

    const config_space logins = servers([](config_space_builder &builder)
                                        { REQUIRE(builder.register_element(unique_element("login", anchor::keyspace("cluster/server")))); }, true);
    const std::string  login  = "<auth><tls/></auth><login>${rel:auth/tls ?? rel:name}</login>";
    CHECK(loaded(logins, "<cluster><server name=\"a\">" + login + "</server><server name=\"b\">" + login + "</server></cluster>", {.selection = "a"}) ==
          "loaded cluster/server/login=a cluster/server/name=a");
    const std::string inherited = "<cluster><server><auth><tls/></auth></server><server name=\"a\"><login>v</login></server><server name=\"b\"><login>${rel:auth/tls ?? v}</login></server></cluster>";
    CHECK(loaded(logins, inherited, {.selection = "a"}) ==
          "layering_violation: unique field 'login' in container 'cluster/server' has duplicate value 'v' across instances: 'a', 'b'");

    const config_space hosts = servers([](config_space_builder &builder)
                                       { REQUIRE(builder.register_element(required_element("h", anchor::keyspace("cluster/server/node")))); });
    CHECK(loaded(hosts, in_server("<node><tls/></node>")) == refused("required field 'cluster/server/node[0]/h' is missing"));
    CHECK(loaded(hosts, in_server("<node><tls/></node><node><h>1</h></node>")) == refused("required field 'cluster/server/node[0]/h' is missing"));
    CHECK(loaded(hosts, in_server("<node><tls><ca>c</ca></tls></node>")) == refused("required field 'cluster/server/node[0]/h' is missing"));
}

TEST_CASE("a source of its own reports an empty container element as an empty element value", "[xml][structural][group]")
{
    const config_space space = servers(bounded(group_bound::exactly, 1));
    CHECK(marked(space, {"cluster/server/auth/tls"}) == "loaded");
    CHECK(marked(space, {"cluster/server/auth/tls", "cluster/server/auth/plain"}) == both_active);
    CHECK(marked(space, {"cluster/server/auth/tls", "cluster/server/auth/mode"}) == "loaded cluster/server/auth/mode=");
    CHECK(marked(space, {"cluster/server/auth/tls", "cluster/server/auth/plain/x"}) ==
          refused("path 'cluster/server/auth/plain/x' is not declared by the schema (did you mean 'cluster/server/auth/plain/user'?)"));
    CHECK(marked(servers(bounded(group_bound::exactly, 1, anchor::keyspace("cluster/server/node"))), {"cluster/server/node[0]"}) == "loaded");
    CHECK(marked(servers([](config_space_builder &) {}, true), {"cluster/server"}) == "loaded");
    CHECK(outcome_with_reason(load_values(space, {{"cluster/server/auth/tls", ""}})) == refused("path 'cluster/server/auth/tls' names a container, which carries no value of its own"));
}

TEST_CASE("the required fields of a server that a source names by an empty container alone are judged", "[xml][structural][required]")
{
    const config_space hosts = servers([](config_space_builder &builder)
                                       { REQUIRE(builder.register_element(required_element("host", anchor::keyspace("cluster/server")))); }, true);
    CHECK(marked(hosts, {"cluster/server[0]/auth"}) == refused("required field 'cluster/server[0]/host' is missing"));

    const auto beside = [&hosts](const std::string &path)
    { return outcome_with_reason(load_config(hosts, source_stack{runtime_source({{path, "h"}}), marking_source{{"cluster/server[0]/auth"}}})); };
    CHECK(beside("cluster/server[1]/host") == refused("required field 'cluster/server[0]/host' is missing"));
    CHECK(beside("cluster/server/host") == "loaded cluster/server[0]/host=h");
    CHECK(beside("cluster/server[0]/host") == "loaded cluster/server[0]/host=h");
}
