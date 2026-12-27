#include "xml/document_checks_support.h"

#include "known_failing/load_test_support.h"

#include "known_failing/xml/entry_points.h"

#include "support/builder_result_test_support.h"

#include "nucleus/error.h"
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
    return sealed_space({element("cluster", anchor::root()),
                         element("host", anchor::keyspace("cluster")),
                         repeated_element("tag", anchor::keyspace("cluster")),
                         element("server", anchor::keyspace("cluster")),
                         element("port", anchor::keyspace("cluster/server")),
                         repeated_element("node", anchor::keyspace("cluster")),
                         element("port", anchor::keyspace("cluster/node"))});
}

config_space keyed_space()
{
    return sealed_space({element("cluster", anchor::root()),
                         element("server", anchor::keyspace("cluster")),
                         primary_key_element("name", anchor::keyspace("cluster/server")),
                         element("port", anchor::keyspace("cluster/server")),
                         element("tls", anchor::keyspace("cluster/server")),
                         element("cert", anchor::keyspace("cluster/server/tls")),
                         element("key", anchor::keyspace("cluster/server/tls"))});
}

config_space space_of_paths()
{
    config_space_builder builder;
    for(const std::string path : {"cluster/host", "cluster/tag", "cluster/server/port"})
        REQUIRE(builder.register_schema(path));
    return builder_result_test::built(builder);
}

void check_refused_by(const config_space &space, const std::string &text, const std::string &message_end)
{
    CAPTURE(text);
    check_refusal(load_document(space, text), message_end);
    check_refusal(load_file(space, text), message_end);
}

void check_refused_by_all(const std::string &text, const std::string &message_end)
{
    check_refused_by(cluster_space(), text, message_end);
    check_refused_by(space_of_paths(), text, message_end);
    check_refused_by(config_space{}, text, message_end);
    check_refused_by(sealed_space({}), text, message_end);
}

void check_undeclared(const config_space &space, const std::string &text, const std::string &path)
{
    CAPTURE(text);
    for(const load_result &result : {load_document(space, text), load_file(space, text)})
    {
        REQUIRE_FALSE(result);
        CAPTURE(result.error().message);
        CHECK(result.error().code == errc::schema_violation);
        CHECK(result.error().message.find(path) != std::string::npos);
    }
}

void check_loaded_by(const config_space &space, const std::string &text, const std::string &leaves)
{
    CAPTURE(text);
    CHECK(outcomes(space, text) == std::vector<std::string>(2, "loaded" + leaves));
}

}

TEST_CASE("a child given twice is refused under every schema", "[xml][sibling]")
{
    check_refused_by_all("<cluster><host>a</host><host>b</host></cluster>",
                         "'cluster/host' is given twice, at line 1, column 10 and line 1, column 24");
    check_refused_by_all("<cluster><host>a</host><host>a</host></cluster>",
                         "'cluster/host' is given twice, at line 1, column 10 and line 1, column 24");
    check_refused_by_all("<cluster><server><port>1</port></server><server><port>2</port></server></cluster>",
                         "'cluster/server' is given twice, at line 1, column 10 and line 1, column 41");
    check_refused_by_all("<cluster><server/><server/></cluster>",
                         "'cluster/server' is given twice, at line 1, column 10 and line 1, column 19");
}

TEST_CASE("an attribute given twice, or beside a child of its name, is refused under every schema", "[xml][sibling]")
{
    check_refused_by_all("<cluster host=\"a\"><host>b</host></cluster>",
                         "'cluster/host' is given twice, at line 1, column 10 and line 1, column 19");
    check_refused_by_all("<cluster host=\"a\"><host>a</host></cluster>",
                         "'cluster/host' is given twice, at line 1, column 10 and line 1, column 19");
    check_refused_by_all("<cluster host=\"a\" host=\"b\"/>",
                         "'cluster/host' is given twice, at line 1, column 10 and line 1, column 19");
    check_refused_by_all("<cluster tag=\"a\"><tag>b</tag></cluster>",
                         "'cluster/tag' is given twice, at line 1, column 10 and line 1, column 18");
    check_refused_by(keyed_space(), "<cluster server=\"x\"><server name=\"a\"/></cluster>",
                     "'cluster/server' is given twice, at line 1, column 10 and line 1, column 21");
}

TEST_CASE("a name given twice is reported before the schema is asked", "[xml][sibling]")
{
    check_undeclared(cluster_space(), "<cluster><zzz/></cluster>", "cluster/zzz");
    check_refused_by(cluster_space(), "<cluster><zzz/><zzz/></cluster>",
                     "'cluster/zzz' is given twice, at line 1, column 10 and line 1, column 16");
}

TEST_CASE("a name given twice is reported at both of its lines", "[xml][sibling]")
{
    const std::string text = "<server>\n"
                             "    <!-- the first -->\n"
                             "    <host>a</host>\n"
                             "    <tls>\n"
                             "        <cert>c</cert>\n"
                             "        <key>k</key>\n"
                             "    </tls>\n"
                             "    <port>1</port>\n"
                             "    <host>b</host>\n"
                             "</server>\n";
    check_refused_by(sealed_space({}), text, "'server/host' is given twice, at line 3, column 5 and line 9, column 5");
}

// U+202E, the right-to-left override, would reorder the message when it is shown: CVE-2021-42574.
TEST_CASE("a path that is given twice is escaped", "[xml][sibling]")
{
    const std::string name = "h\xE2\x80\xAEx";
    check_refused_by(sealed_space({}), "<c><" + name + "/><" + name + "/></c>",
                     "'c/h\\xe2\\x80\\xaex' is given twice, at line 1, column 4 and line 1, column 10");
}

TEST_CASE("two containers of one name in one instance are refused without a shared field", "[xml][sibling]")
{
    const std::string both = "<tls><cert>c</cert></tls><tls><key>k</key></tls></server></cluster>";
    check_refused_by(keyed_space(), "<cluster><server>" + both,
                     "'cluster/server/tls' is given twice, at line 1, column 18 and line 1, column 43");
    check_refused_by(keyed_space(), "<cluster><server name=\"a\">" + both,
                     "'cluster/server/a/tls' is given twice, at line 1, column 27 and line 1, column 52");
}

TEST_CASE("a key given twice in one instance is refused, also with equal values", "[xml][sibling]")
{
    const std::string places = "'cluster/server/a/name' is given twice, at line 1, column 18 and line 1, column ";
    check_refused_by(keyed_space(), "<cluster><server name=\"a\"><name>b</name></server></cluster>", places + "27");
    check_refused_by(keyed_space(), "<cluster><server name=\"a\"><name>a</name></server></cluster>", places + "27");
    check_refused_by(keyed_space(), "<cluster><server name=\"a\"><name><x/></name></server></cluster>", places + "27");
    check_refused_by(keyed_space(), "<cluster><server><name>a</name><name>b</name></server></cluster>", places + "32");
}

TEST_CASE("two instances of one key are refused at both places", "[xml][sibling]")
{
    const std::string places = "duplicate primary-key value 'a' in container 'cluster/server', at line 1, column 10 and line 2, column 1";
    check_refused_by(keyed_space(), "<cluster><server name=\"a\"/>\n<server name=\"a\"/></cluster>", places);
    check_refused_by(keyed_space(), "<cluster><server><name>a</name></server>\n<server name=\"a\"/></cluster>", places);
}

TEST_CASE("siblings of a repeated or a keyed element load", "[xml][sibling]")
{
    check_loaded_by(cluster_space(), "<cluster><tag>a</tag><tag/></cluster>", " cluster/tag[0]=a cluster/tag[1]=");
    check_loaded_by(cluster_space(), "<cluster><node><port>1</port></node><node port=\"2\"/></cluster>", " cluster/node[0]/port=1 cluster/node[1]/port=2");
    check_loaded_by(keyed_space(), "<cluster><server/><server/></cluster>", "");
    const load_result result = load_document(keyed_space(), "<cluster><server name=\"a\"/><server name=\"b\" port=\"2\"/></cluster>", {.selection = "b"});
    CHECK(outcome(result) == "loaded cluster/server/name=b cluster/server/port=2");
}

TEST_CASE("an attribute that directs the reader leaves its name to a child", "[xml][sibling]")
{
    check_undeclared(cluster_space(), "<cluster inherit=\"none\"><inherit/></cluster>", "cluster/inherit");
    check_undeclared(keyed_space(), "<cluster><server name=\"a\" extend=\"narrow\"><extend/></server></cluster>", "cluster/server/a/extend");
    check_loaded_by(sealed_space({}), "<cluster inherit=\"none\"><inherit>a</inherit></cluster>", " cluster/inherit=a");
}
