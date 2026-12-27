#include "xml/document_checks_support.h"

#include "known_failing/load_test_support.h"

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

config_space server_space()
{
    return sealed_space({element("cluster", anchor::root()),
                         element("server", anchor::keyspace("cluster")),
                         primary_key_element("name", anchor::keyspace("cluster/server")),
                         element("port", anchor::keyspace("cluster/server")),
                         element("protocol", anchor::keyspace("cluster/server")),
                         repeated_element("label", anchor::keyspace("cluster/server")),
                         element("tls", anchor::keyspace("cluster/server")),
                         element("cert", anchor::keyspace("cluster/server/tls")),
                         element("key", anchor::keyspace("cluster/server/tls")),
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

void check_loaded(const std::vector<std::string> &servers, const std::string &leaves)
{
    const std::string text = cluster_of(servers);
    CAPTURE(text);
    CHECK(outcomes(server_space(), text) == std::vector<std::string>(2, "loaded" + leaves));
}

void check_refused(const std::vector<std::string> &servers, const std::string &message_end)
{
    const std::string text = cluster_of(servers);
    CAPTURE(text);
    check_refusal(load_document(server_space(), text), message_end);
    check_refusal(load_file(server_space(), text), message_end);
}

}

TEST_CASE("anonymous instances that share no value give one template", "[xml][anonymous]")
{
    check_loaded({"<server><port>1</port></server>", "<server><protocol>t</protocol></server>"},
                 " cluster/server/port=1 cluster/server/protocol=t");
    check_loaded({"<server port=\"1\"/>", "<server/>", "<server protocol=\"t\"/>"},
                 " cluster/server/port=1 cluster/server/protocol=t");
    check_loaded({"<server><tls><cert>c</cert></tls></server>", "<server><tls><key>k</key></tls></server>"},
                 " cluster/server/tls/cert=c cluster/server/tls/key=k");
}

TEST_CASE("a value given in two anonymous instances is refused at both places", "[xml][anonymous]")
{
    const std::string port_twice = "'cluster/server/port' is given twice, at line 2, column 9 and line 3, column 9";
    check_refused({"<server><port>1</port></server>", "<server><port>2</port></server>"}, port_twice);
    check_refused({"<server><port>1</port></server>", "<server><port>1</port></server>"}, port_twice);
    check_refused({"<server port=\"1\"/>", "<server><port>2</port></server>"}, port_twice);
    check_refused({"<server><port>1</port></server>", "<server port=\"2\"/>"}, port_twice);
    check_refused({"<server port=\"1\"/>", "<server port=\"2\"/>"}, port_twice);
    check_refused({"<server><port/></server>", "<server><port/></server>"}, port_twice);
    check_refused({"<server port=\"1\"/>", "<server protocol=\"t\"/>", "<server port=\"2\"/>"},
                  "'cluster/server/port' is given twice, at line 2, column 9 and line 4, column 9");
}

TEST_CASE("a value given in two anonymous instances is refused at any depth", "[xml][anonymous]")
{
    const std::string cert_twice = "'cluster/server/tls/cert' is given twice, at line 2, column 14 and line 3, column 14";
    check_refused({"<server><tls><cert>c</cert></tls></server>", "<server><tls><cert>d</cert></tls></server>"}, cert_twice);
    check_refused({"<server><tls><cert>c</cert></tls></server>", "<server><tls cert=\"d\"/></server>"}, cert_twice);
}

TEST_CASE("an empty container element may stand in every anonymous instance", "[xml][anonymous]")
{
    check_loaded({"<server><tls/></server>", "<server><tls/></server>"}, "");
    check_loaded({"<server><tls/></server>", "<server><tls><cert>c</cert></tls></server>", "<server><tls/></server>"},
                 " cluster/server/tls/cert=c");
}

TEST_CASE("the ordinals of repeated elements continue across anonymous instances", "[xml][anonymous]")
{
    const std::string both = " cluster/server/label[0]=x cluster/server/label[1]=y cluster/server/route[0]/port=1 cluster/server/route[1]/port=2";
    check_loaded({"<server><route><port>1</port></route><label>x</label></server>",
                  "<server><route><port>2</port></route><label>y</label></server>"},
                 both);
    check_loaded({"<server label=\"x\"><route port=\"1\"/></server>", "<server label=\"y\"><route port=\"2\"/></server>"}, both);
    check_refused({"<server><route port=\"1\"/></server>", "<server><route port=\"2\"><port>3</port></route></server>"},
                  "'cluster/server/route[1]/port' is given twice, at line 3, column 16 and line 3, column 25");
}

TEST_CASE("a named instance may give a value of the template again", "[xml][anonymous]")
{
    const std::string named = "<server name=\"a\"><port>2</port></server>";
    const std::string won   = " cluster/server/name=a cluster/server/port=2 cluster/server/protocol=t";
    check_loaded({"<server><port>1</port><protocol>t</protocol></server>", named}, won);
    check_loaded({"<server><port>1</port></server>", named, "<server><protocol>t</protocol></server>"}, won);
    check_refused({"<server><port>1</port></server>", named, "<server><port>3</port></server>"},
                  "'cluster/server/port' is given twice, at line 2, column 9 and line 4, column 9");
}
