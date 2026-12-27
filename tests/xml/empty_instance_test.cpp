#include "xml/document_checks_support.h"

#include "known_failing/load_test_support.h"
#include "known_failing/document_test_support.h"

#include "known_failing/xml/entry_points.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::known_failing;
using document_checks_test::check_refusal;

namespace {

config_space cluster_space()
{
    const anchor below_server = anchor::keyspace("cluster/server");
    return sealed_space({element("cluster", anchor::root()),
                         repeated_element("tag", anchor::keyspace("cluster")),
                         repeated_element("node", anchor::keyspace("cluster")),
                         element("port", anchor::keyspace("cluster/node")),
                         element("tls", anchor::keyspace("cluster/node")),
                         element("cert", anchor::keyspace("cluster/node/tls")),
                         element("server", anchor::keyspace("cluster")),
                         primary_key_element("name", below_server),
                         element("port", below_server),
                         repeated_element("route", below_server),
                         element("port", anchor::keyspace("cluster/server/route"))});
}

std::string in_cluster(const std::string &content)
{
    return "<cluster>" + content + "</cluster>";
}

void check_refused(const config_space &space, const std::string &text, const std::string &message_end, const load_options &options = {})
{
    CAPTURE(text);
    check_refusal(load_document(space, text, options), message_end);
    check_refusal(load_file(space, text, options), message_end);
}

void check_loaded(const std::string &content, const std::string &expected)
{
    CAPTURE(content);
    CHECK(outcomes(cluster_space(), in_cluster(content)) == std::vector<std::string>(2, expected));
}

}

TEST_CASE("an empty repeated instance is refused with its ordinal and its place", "[xml][empty_instance]")
{
    const config_space space = cluster_space();
    for(const std::string node : {"<node/>", "<node></node>", "<node> \n </node>", "<node><!-- none --></node>", "<node>&#32;</node>"})
    {
        check_refused(space, in_cluster(node), "the repeated element 'cluster/node[0]' is empty, at line 1, column 10");
        check_refused(space, in_cluster("<node><port>1</port></node>" + node), "the repeated element 'cluster/node[1]' is empty, at line 1, column 37");
        check_refused(space, in_cluster(node + "<node><port>1</port></node>"), "the repeated element 'cluster/node[0]' is empty, at line 1, column 10");
    }
}

TEST_CASE("an empty repeated instance is refused alike whichever server is selected", "[xml][empty_instance]")
{
    const config_space space    = cluster_space();
    const std::string  document = in_cluster("<server name=\"a\"><route/></server><server name=\"b\"><port>1</port></server>");
    const std::string  message  = "malformed_source: source 'stack[0]': the repeated element 'cluster/server/a/route[0]' is empty, at line 1, column 27";
    for(const load_options &options : {load_options{.selection = "a"}, load_options{.selection = "b"}, load_options{}})
    {
        CAPTURE(options.selection.value_or("none"));
        CHECK(outcome_with_reason(load_document(space, document, options)) == message);
        CHECK(outcome_with_reason(load_file(space, document, options)) == message);
        check_refused(space, in_cluster("<server><route/></server><server name=\"a\"/><server name=\"b\"/>"),
                      "the repeated element 'cluster/server/route[0]' is empty, at line 1, column 18", options);
    }
}

TEST_CASE("an empty document root that is a repeated container is refused", "[xml][empty_instance]")
{
    const config_space space = sealed_space({repeated_element("node", anchor::root()), element("port", anchor::keyspace("node"))});
    check_refused(space, "\n<node/>", "the repeated element 'node' is empty, at line 2, column 1");
}

TEST_CASE("a repeated leaf without text is the empty string", "[xml][empty_instance]")
{
    check_loaded("<tag/>", "loaded cluster/tag[0]=");
    check_loaded("<tag>a</tag><tag></tag>", "loaded cluster/tag[0]=a cluster/tag[1]=");
}

TEST_CASE("an attribute or a child element makes a repeated instance not empty", "[xml][empty_instance]")
{
    check_loaded("<node port=\"\"/>", "loaded cluster/node[0]/port=");
    check_loaded("<node><port/></node>", "loaded cluster/node[0]/port=");
    check_loaded("<node><tls/></node>", "loaded");
    check_loaded("<node extend=\"wide\"/>", "layering_violation");
}

TEST_CASE("a repeated instance that holds only text keeps its own refusal", "[xml][empty_instance]")
{
    for(const std::string text : {"x", "<![CDATA[]]>", "<![CDATA[ ]]>"})
        check_refused(cluster_space(), in_cluster("<node>" + text + "</node>"), "element 'cluster/node[0]' is a declared container but carries only character data, at line 1, column 10");
}

TEST_CASE("an empty element without a key on a container with a primary key adds nothing", "[xml][empty_instance]")
{
    check_loaded("<server/>", "loaded");
    check_loaded("<server/><server><port>1</port></server>", "loaded cluster/server/port=1");
}
