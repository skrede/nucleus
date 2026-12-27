#include "known_failing/load_test_support.h"

#include "known_failing/xml/entry_points.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/utility/escaped_text.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <optional>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

config_space server_space(const std::string &key_field = "name")
{
    return sealed_space({element("cluster", anchor::root()),
                         element("server", anchor::keyspace("cluster")),
                         primary_key_element(key_field, anchor::keyspace("cluster/server")),
                         element("port", anchor::keyspace("cluster/server")),
                         repeated_element("label", anchor::keyspace("cluster/server")),
                         element("tls", anchor::keyspace("cluster/server")),
                         element("cert", anchor::keyspace("cluster/server/tls")),
                         repeated_element("route", anchor::keyspace("cluster/server")),
                         element("port", anchor::keyspace("cluster/server/route"))});
}

// The first server stands on line 2, and each one after it on the next line.
std::string cluster_of(const std::vector<std::string> &servers)
{
    std::string text = "<cluster>\n";
    for(const std::string &server : servers)
        text += server + "\n";
    return text + "</cluster>";
}

void check_loaded(const std::vector<std::string> &servers, const std::string &leaves, const load_options &options = {})
{
    const std::string text = cluster_of(servers);
    CAPTURE(text);
    CHECK(outcomes(server_space(), text, options) == std::vector<std::string>(2, "loaded" + leaves));
}

// A server `b` ends every document, so that each selection has its instance.
void check_twice(std::vector<std::string> servers, const std::string &path, const std::string &places, const config_space &space = server_space())
{
    servers.push_back("<server name=\"b\"/>");
    const std::string text    = cluster_of(servers);
    const std::string refusal = "malformed_source: source 'stack[0]': '" + path + "' is given twice, at " + places;
    CAPTURE(text);
    for(const std::optional<std::string> &selection : {std::optional<std::string>(), std::optional<std::string>("a"), std::optional<std::string>("b")})
    {
        const load_options options{.selection = selection};
        CHECK(escaped_text(outcome_with_reason(load_document(space, text, options))) == refusal);
        CHECK(escaped_text(outcome_with_reason(load_file(space, text, options))) == refusal);
    }
}

}

TEST_CASE("a value given by a named instance and by an element that is read as its key is refused at both places", "[xml][shared]")
{
    check_twice({"<server name=\"a\"><port>1</port></server>", "<server><a><port>2</port></a></server>"},
                "cluster/server/a/port", "line 2, column 18 and line 3, column 12");
    check_twice({"<server><a><port>2</port></a></server>", "<server name=\"a\"><port>1</port></server>"},
                "cluster/server/a/port", "line 2, column 12 and line 3, column 18");
    check_twice({"<server name=\"a\"><port>1</port></server>", "<server><a><port>1</port></a></server>"},
                "cluster/server/a/port", "line 2, column 18 and line 3, column 12");
    check_twice({"<server name=\"a\" port=\"1\"/>", "<server><a><port>2</port></a></server>"},
                "cluster/server/a/port", "line 2, column 18 and line 3, column 12");
    check_twice({"<server><name>a</name><port>1</port></server>", "<server><a port=\"2\"/></server>"},
                "cluster/server/a/port", "line 2, column 23 and line 3, column 12");
    check_twice({"<server name=\"a\"/>", "<server><port>1</port></server>", "<server><a port=\"\"/></server>", "<server><a><port/></a></server>"},
                "cluster/server/a/port", "line 4, column 12 and line 5, column 12");
}

TEST_CASE("a value shared by a named and an anonymous instance is refused at any depth", "[xml][shared]")
{
    check_twice({"<server name=\"a\"><tls><cert>c</cert></tls></server>", "<server><a><tls cert=\"d\"/></a></server>"},
                "cluster/server/a/tls/cert", "line 2, column 23 and line 3, column 17");
    check_twice({"<server><a><tls><cert>c</cert></tls></a></server>", "<server name=\"a\"><tls><cert>d</cert></tls></server>"},
                "cluster/server/a/tls/cert", "line 2, column 17 and line 3, column 23");
}

TEST_CASE("the key of a named instance is one of the values that no other instance may give", "[xml][shared]")
{
    const std::string by_element = "<server><a><name>b</name></a></server>";
    check_twice({"<server name=\"a\"/>", by_element}, "cluster/server/a/name", "line 2, column 9 and line 3, column 12");
    check_twice({"<server><port>1</port><name>a</name></server>", by_element}, "cluster/server/a/name", "line 2, column 23 and line 3, column 12");
    check_twice({by_element, "<server><name>a</name></server>"}, "cluster/server/a/name", "line 2, column 12 and line 3, column 9");
}

TEST_CASE("a key field named like a grammar attribute is compared too", "[xml][shared]")
{
    check_twice({"<server extend=\"wide\"/>", "<server><wide><extend>b</extend></wide></server>"},
                "cluster/server/wide/extend", "line 2, column 9 and line 3, column 15", server_space("extend"));
    check_twice({"<server extend=\"wide\"><extend>b</extend></server>"},
                "cluster/server/wide/extend", "line 2, column 9 and line 2, column 23", server_space("extend"));
}

TEST_CASE("a named and an anonymous instance that share no value load together", "[xml][shared]")
{
    const std::string both = " cluster/server/name=a cluster/server/port=1 cluster/server/tls/cert=c";
    check_loaded({"<server name=\"a\"><port>1</port></server>", "<server><a><tls><cert>c</cert></tls></a></server>"}, both);
    check_loaded({"<server><a><tls><cert>c</cert></tls></a></server>", "<server name=\"a\"><port>1</port></server>"}, both);
}

TEST_CASE("a template and other named instances may still give the same fields", "[xml][shared]")
{
    check_loaded({"<server><port>1</port></server>", "<server name=\"a\"><port>2</port></server>"},
                 " cluster/server/name=a cluster/server/port=2");
    const std::vector<std::string> two{"<server name=\"a\"><port>1</port></server>", "<server name=\"b\"><port>2</port></server>"};
    check_loaded(two, " cluster/server/name=a cluster/server/port=1", {.selection = "a"});
    check_loaded(two, " cluster/server/name=b cluster/server/port=2", {.selection = "b"});
}

TEST_CASE("the ordinals of repeated elements continue from a named to an anonymous instance", "[xml][shared]")
{
    const std::string leaves = " cluster/server/label[0]=x cluster/server/label[1]=y cluster/server/name=a"
                               " cluster/server/route[0]/port=1 cluster/server/route[1]/port=2";
    check_loaded({"<server name=\"a\"><label>x</label><route port=\"1\"/></server>", "<server><a><label>y</label><route port=\"2\"/></a></server>"}, leaves);
    check_loaded({"<server><a><label>x</label><route port=\"1\"/></a></server>", "<server name=\"a\"><label>y</label><route port=\"2\"/></server>"}, leaves);
}

TEST_CASE("an empty container element in a named and in an anonymous instance is no shared value", "[xml][shared]")
{
    check_loaded({"<server name=\"a\"><tls/></server>", "<server><a><port>1</port><tls/></a></server>"},
                 " cluster/server/name=a cluster/server/port=1");
    const std::string text = cluster_of({"<server name=\"a\"><tls/></server>", "<server><a><tls/></a></server>"});
    CHECK(outcomes(server_space(), text) == std::vector<std::string>(2, "schema_violation"));
}
