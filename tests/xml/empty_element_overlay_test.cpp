#include "xml/persist_test_support.h"
#include "xml/empty_container_support.h"

#include "schema/artifact_replay_support.h"

#include "known_failing/load_test_support.h"
#include "known_failing/document_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::artifact_replay_test;
using empty_container_test::bounded;
using empty_container_test::refused_group;

namespace {

const anchor         below_cluster = anchor::keyspace("cluster");
const anchor         below_server  = anchor::keyspace("cluster/server");
const schema_element server_key    = primary_key_element("name", below_server);

// cluster / the containers, the last of them `at` / {label, plain, tls / ca}, which holds at least one of `plain` and `tls`.
config_space guarded(std::vector<schema_element> elements, const std::string &at)
{
    const anchor         holder = anchor::keyspace(at);
    config_space_builder builder;
    elements.insert(elements.begin(), element("cluster", anchor::root()));
    for(const std::string name : {"label", "plain", "tls"})
        elements.push_back(element(name, holder));
    elements.push_back(element("ca", anchor::keyspace(at + "/tls")));
    for(const schema_element &each : elements)
        REQUIRE(builder.register_element(each));
    bounded(group_bound::at_least, 1, holder)(builder);
    return builder_result_test::built(builder);
}

std::string over_its_document(artifact form, const config_space &space, const std::string &document, const load_options &options)
{
    const load_result first = known_failing::load_document(space, document, options);
    INFO(outcome_with_reason(first));
    REQUIRE(first);
    const rendering text = rendered(form, *first, space);
    REQUIRE(text);
    return outcome_with_reason(replayed(form, *text, source_handle(xml_persist_test::xml_of(document)), space, options));
}

void check_replays(artifact form, const config_space &space, const std::string &document, const load_options &options = {})
{
    CAPTURE(form, document);
    CHECK(over_its_document(form, space, document, options) == known_failing::outcome(known_failing::load_document(space, document, options)));
}

}

// docs/cli-grammar.md, "Flat replay and repeated anchors".
TEST_CASE("the environment artifact of a repeated instance drops the empty element that satisfies a group", "[xml][emit][structural][env][argv][repeated]")
{
    const config_space server   = guarded({repeated_element("server", below_cluster)}, "cluster/server");
    const std::string  servers  = "<cluster><server><label>L</label><tls/></server></cluster>";
    const config_space node     = guarded({element("server", below_cluster), server_key, repeated_element("node", below_server)}, "cluster/server/node");
    const std::string  selected = R"(<cluster><server name="a"><node><label>L</label><tls/></node></server></cluster>)";
    CHECK(over_its_document(artifact::env, server, servers, {}) == refused_group("cluster/server[0]", "at least", 0, "none"));
    CHECK(over_its_document(artifact::env, node, selected, {.selection = "a"}) == refused_group("cluster/server/node[0]", "at least", 0, "none"));
    check_replays(artifact::argv, server, servers);
    check_replays(artifact::argv, node, selected, {.selection = "a"});
}

TEST_CASE("the flat artifacts of an instance that they do not replace keep its empty element", "[xml][emit][structural][env][argv]")
{
    const config_space single   = guarded({element("server", below_cluster)}, "cluster/server");
    const config_space keyed    = guarded({element("server", below_cluster), server_key}, "cluster/server");
    const config_space repeated = guarded({repeated_element("server", below_cluster)}, "cluster/server");
    for(const artifact form : flat_artifacts)
    {
        check_replays(form, single, "<cluster><server><label>L</label><tls/></server></cluster>");
        check_replays(form, keyed, R"(<cluster><server name="a"><label>L</label><tls/></server></cluster>)", {.selection = "a"});
        check_replays(form, repeated, "<cluster><server><tls/></server></cluster>");
    }
}
