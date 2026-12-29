#include "xml/empty_container_support.h"
#include "xml/document_rendering_test_support.h"

#include "known_failing/load_test_support.h"
#include "known_failing/document_test_support.h"

#include "nucleus/config.h"
#include "nucleus/format.h"
#include "nucleus/config_space.h"

#include "nucleus/env/env_emitter.h"

#include "nucleus/xml/xml_emitter.h"

#include "nucleus/argv/argv_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/constraint_group.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::empty_container_test;
using namespace nucleus::document_rendering_test;
using known_failing::load_document;
using known_failing::load_values;
using known_failing::outcome_with_reason;

namespace {

void with_ports(config_space_builder &builder)
{
    REQUIRE(builder.register_element(element("port", anchor::keyspace("cluster/server"))));
    REQUIRE(builder.register_element(element("port", anchor::keyspace("cluster/server/node"))));
}

config_space one_mode(bool keyed = false)
{
    return servers([](config_space_builder &builder)
                   { with_ports(builder); bounded(group_bound::exactly, 1)(builder); }, keyed);
}

// The configuration does not show an empty element, so the document of the reloaded one tells whether it came back.
void check_round_trip(const config_space &space, const load_result &first, const load_options &options = {}, const std::string &space_name = "")
{
    INFO(outcome_with_reason(first));
    REQUIRE(first);
    for(const bool blind : {false, true})
    {
        const auto render = [&](const config &from)
        { return blind ? xml::render_document_schema_blind(from, space_name) : xml::render_document(from, space, space_name); };
        const rendering text = render(*first);
        INFO((text ? *text : text.error().message));
        REQUIRE(text);
        const load_result again = loaded(*text, space_name, space, options);
        CHECK(outcome_with_reason(again) == outcome(first));
        REQUIRE(again);
        CHECK(render(*again).value_or("refused") == *text);
    }
}

// Without a schema each element without content is read as a value, so the reader itself shows which ones a document holds.
std::string elements_of(const rendering &text, const std::string &space_name = "")
{
    return text ? outcome(loaded(*text, space_name)) : text.error().message;
}

load_result layered(const config_space &space, const std::string &below, const std::string &above, const load_options &options = {})
{
    return load_config(space, source_stack{xml_persist_test::xml_of(below), xml_persist_test::xml_of(above)}, options);
}

}

TEST_CASE("a document whose constraint group only an empty element satisfies loads again after it was emitted", "[xml][emit][structural]")
{
    const load_result first = load_document(one_mode(), in_server("<auth><tls/></auth><port>80</port>"));
    CHECK(outcome(first) == "loaded cluster/server/port=80");
    check_round_trip(one_mode(), first);
    CHECK(elements_of(xml::render_document(*first, one_mode())) == "loaded cluster/server/auth/tls= cluster/server/port=80");
    CHECK(outcome_with_reason(load_document(one_mode(), in_server("<auth/><port>80</port>"))) == refused_group("cluster/server/auth", "exactly", 0, "none"));
}

TEST_CASE("an empty element is written beside a value and beside other empty elements", "[xml][emit][structural]")
{
    const config_space space = servers(with_ports);
    for(const std::string content : {"<auth><tls/><mode>m</mode></auth>", "<auth><mode>m</mode><tls/></auth>", "<auth><plain/><tls/></auth><port>1</port>", "<port>1</port><auth/>"})
    {
        CAPTURE(content);
        check_round_trip(space, load_document(space, in_server(content)));
    }
    CHECK(elements_of(xml::render_document(*load_document(space, in_server("<auth><tls/><mode>m</mode><plain/></auth>")), space)) ==
          "loaded cluster/server/auth/mode=m cluster/server/auth/plain= cluster/server/auth/tls=");
}

TEST_CASE("an empty element whose content another layer gives is written once", "[xml][emit][structural][layer]")
{
    const config_space space = one_mode();
    const std::string  empty = in_server("<auth><tls/></auth>");
    const std::string  full  = in_server("<auth><tls><ca>c</ca></tls></auth>");
    for(const load_result &first : {layered(space, empty, full), layered(space, full, empty)})
    {
        check_round_trip(space, first);
        CHECK(elements_of(xml::render_document(*first, space)) == "loaded cluster/server/auth/tls/ca=c");
    }
    const load_result nested = layered(space, in_server("<auth/><port>1</port>"), empty);
    check_round_trip(space, nested);
    CHECK(elements_of(xml::render_document(*nested, space)) == "loaded cluster/server/auth/tls= cluster/server/port=1");
}

TEST_CASE("an empty root element is written back without a space name", "[xml][emit][structural]")
{
    const config_space space = servers(with_ports);
    const load_result  first = load_document(space, "<cluster/>");
    CHECK(outcome(first) == "loaded");
    check_round_trip(space, first);
}

TEST_CASE("an empty root element stands beneath the space name", "[xml][emit][structural]")
{
    const config_space space = servers(with_ports);
    const load_result  first = load_document(space, "<cluster/>");
    check_round_trip(space, first, {}, "site");
    CHECK(elements_of(xml::render_document(*first, space, "site"), "site") == "loaded cluster=");
}

TEST_CASE("a loaded configuration without a key and without an empty element is written only under a space name", "[xml][emit][structural]")
{
    const config_space space = servers(with_ports);
    const load_result  first = load_values(space, {});
    REQUIRE(first);
    check_refused(xml::render_document(*first, space), "this one would have none; give a space name");
    check_refused(xml::render_document_schema_blind(*first), "this one would have none; give a space name");
    check_round_trip(space, first, {}, "site");
}

TEST_CASE("the flat formats have no line for an empty element", "[xml][emit][structural][env][argv]")
{
    const load_result first = load_document(one_mode(), in_server("<auth><tls/></auth><port>80</port>"));
    REQUIRE(first);
    CHECK(env::render_document(*first).value_or("refused") == "cluster/server/port=80\n");
    CHECK(argv::render_document(*first).value_or("refused") == "--cluster-server-port=80\n");
    CHECK(outcome(load_config(one_mode(), source_stack{xml_persist_test::xml_of(in_server("<auth><tls/></auth>")), runtime_source({{"cluster/server/port", "80"}})})) == "loaded cluster/server/port=80");
    CHECK(outcome_with_reason(load_config(one_mode(), source_stack{xml_persist_test::xml_of(in_server("<auth/>")), runtime_source({{"cluster/server/port", "80"}})})) == refused_group("cluster/server/auth", "exactly", 0, "none"));
}

TEST_CASE("an instance that holds an empty element alone keeps its place", "[xml][emit][structural][repeated]")
{
    const config_space space = servers(with_ports);
    const std::string  bare  = "<node><tls/></node>";
    const std::string  full  = "<node><port>1</port></node>";
    CHECK(outcome(load_document(space, in_server(bare + full))) == "loaded cluster/server/node[1]/port=1");
    for(const std::string &nodes : {bare + full, full + bare, nucleus::format("{0}{0}{1}", bare, full), nucleus::format("{0}{1}{0}", full, bare), nucleus::format("{0}{0}<port>1</port>", bare)})
    {
        CAPTURE(nodes);
        check_round_trip(space, load_document(space, in_server(nodes)));
    }
}

TEST_CASE("the empty element of an anonymous instance is written in the selected one", "[xml][emit][structural][key]")
{
    const config_space space = one_mode(true);
    for(const std::string own : {R"(<server name="a"><port>1</port></server><server name="b"><port>2</port></server>)", R"(<server name="a"/><server name="b"/>)", R"(<server name="a"><auth/></server>)"})
    {
        CAPTURE(own);
        const load_result first = load_document(space, nucleus::format("<cluster><server><auth><tls/></auth></server>{}</cluster>", own), {.selection = "a"});
        check_round_trip(space, first, {.selection = "a"});
        CHECK(elements_of(xml::render_document(*first, space)).starts_with("loaded cluster/server/auth/tls= cluster/server/name=a"));
    }
    check_round_trip(space, load_document(space, "<cluster><server><auth><tls/></auth></server><server><port>1</port></server></cluster>"));
}

TEST_CASE("an empty element of a server that is not selected is not written", "[xml][emit][structural][key]")
{
    const config_space space = servers(with_ports, true);
    const load_result  first = load_document(space, R"(<cluster><server name="a"><port>1</port></server><server name="b"><auth><tls/></auth></server></cluster>)", {.selection = "a"});
    check_round_trip(space, first, {.selection = "a"});
    CHECK(elements_of(xml::render_document(*first, space)) == "loaded cluster/server/name=a cluster/server/port=1");
}
