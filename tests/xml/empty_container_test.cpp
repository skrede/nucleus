#include "known_failing/load_test_support.h"
#include "known_failing/document_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

const load_options select_a{.selection = "a"};
const std::string  suggests_port = " (did you mean 'cluster/server/port'?)";

std::vector<schema_element> server_elements()
{
    const anchor below_server = anchor::keyspace("cluster/server");
    return {element("cluster", anchor::root()),
            element("server", anchor::keyspace("cluster")),
            element("port", below_server),
            element("auth", below_server),
            element("user", anchor::keyspace("cluster/server/auth")),
            repeated_element("tag", below_server),
            repeated_element("node", below_server),
            element("port", anchor::keyspace("cluster/server/node"))};
}

config_space plain_servers()
{
    return sealed_space(server_elements());
}

config_space keyed_servers()
{
    std::vector<schema_element> elements = server_elements();
    elements.push_back(primary_key_element("name", anchor::keyspace("cluster/server")));
    return sealed_space(elements);
}

config_space keyed_root()
{
    return sealed_space({primary_key_element("name", anchor::root()),
                         element("port", anchor::root()),
                         element("auth", anchor::root()),
                         element("user", anchor::keyspace("auth"))});
}

std::string in_cluster(const std::string &content)
{
    return "<cluster>" + content + "</cluster>";
}

std::string outcome_of(const config_space &space, const std::string &content)
{
    return outcome(load_document(space, in_cluster(content)));
}

void check_refused(const load_result &result, errc code, const std::string &part)
{
    INFO(outcome(result));
    CHECK_FALSE(result);
    if(result)
        return;
    CAPTURE(result.error().message);
    CHECK(result.error().code == code);
    CHECK(result.error().message.find(part) != std::string::npos);
}

void check_undeclared(const load_result &result, const std::string &path, const std::string &suggestion = {})
{
    check_refused(result, errc::schema_violation, "path '" + path + "' is not declared by the schema" + suggestion);
}

}

TEST_CASE("an empty declared container in a document stores nothing", "[xml][structural]")
{
    for(const config_space &space : {plain_servers(), keyed_servers()})
        for(const std::string content : {"<server/>", "<server></server>", "<server> \n </server>", "<server><!-- none --></server>", "<server><auth/></server>"})
        {
            CAPTURE(content);
            const load_result result = load_document(space, in_cluster(content));
            REQUIRE(result);
            CHECK(result->keys().empty());
            CHECK_FALSE(result->contains("cluster/server"));
        }
    CHECK(outcome_of(keyed_servers(), "<server name=\"a\"><auth/><port>1</port></server>") == "loaded cluster/server/name=a cluster/server/port=1");
    CHECK(outcome(load_document(plain_servers(), "<cluster/>")) == "loaded");
}

TEST_CASE("text on a container in a document is refused", "[xml][structural]")
{
    for(const std::string content : {"80", "<![CDATA[ ]]>", "<![CDATA[]]>"})
    {
        CAPTURE(content);
        check_refused(load_document(plain_servers(), in_cluster("<server>" + content + "</server>")), errc::schema_violation, "path 'cluster/server' names a container");
        check_refused(load_document(plain_servers(), in_cluster(content)), errc::schema_violation, "path 'cluster' names a container");
    }
}

TEST_CASE("an empty leaf in a document is still the empty string", "[xml][structural]")
{
    CHECK(outcome_of(plain_servers(), "<server><port></port><tag/><tag>b</tag></server>") == "loaded cluster/server/port= cluster/server/tag[0]= cluster/server/tag[1]=b");
    check_refused(load_document(plain_servers(), in_cluster("<server><node/><node><port>1</port></node></server>")), errc::malformed_source,
                  "the repeated element 'cluster/server/node[0]' is empty, at line 1, column 18");
}

TEST_CASE("an empty undeclared element beneath an anonymous instance is refused", "[xml][structural]")
{
    const config_space space = keyed_servers();
    check_undeclared(load_document(space, in_cluster("<server><prot/><port>1</port></server>")), "cluster/server/prot", suggests_port);
    check_undeclared(load_document(space, in_cluster("<server><prot/></server>")), "cluster/server/prot", suggests_port);
    check_undeclared(load_document(space, in_cluster("<server name=\"a\"><port>1</port></server><server><prot/></server>"), select_a), "cluster/server/prot", suggests_port);
    check_undeclared(load_document(space, in_cluster("<server name=\"a\"><prot/></server>")), "cluster/server/a/prot", suggests_port);
}

TEST_CASE("an undeclared element that holds only empty containers is refused", "[xml][structural]")
{
    const config_space space = keyed_servers();
    check_undeclared(load_document(space, in_cluster("<server><prot><auth/></prot></server>")), "cluster/server/prot", suggests_port);
    check_undeclared(load_document(space, in_cluster("<server><prot><auth/></prot><port>1</port></server>")), "cluster/server/prot", suggests_port);
    check_undeclared(load_document(space, in_cluster("<server name=\"a\"><port>1</port></server><server><prot><auth/></prot></server>"), select_a), "cluster/server/prot", suggests_port);
    CHECK(outcome_of(space, "<server><prot><port>1</port></prot></server>") == "loaded cluster/server/port=1");
}

TEST_CASE("an undeclared document root is refused when the key is anchored at the root", "[xml][structural]")
{
    for(const std::string document : {"<zzz/>", "<zzz><auth/></zzz>", "<zzz inherit=\"none\"><auth/></zzz>"})
    {
        CAPTURE(document);
        check_undeclared(load_document(keyed_root(), document), "zzz");
    }
    CHECK(outcome(load_document(keyed_root(), "<zzz><auth/><port>1</port></zzz>")) == "loaded port=1");
    CHECK(outcome(load_document(keyed_root(), "<auth/>")) == "loaded");
}

TEST_CASE("extend is an ordinary element where it is not an attribute", "[xml][structural]")
{
    const config_space space = plain_servers();
    check_undeclared(load_document(space, in_cluster("<server><node><port>2</port><extend>x</extend></node></server>")), "cluster/server/node[0]/extend");
    check_undeclared(load_document(space, in_cluster("<server><node><extend/></node></server>")), "cluster/server/node[0]/extend");
    check_refused(load_document(space, in_cluster("<server><node extend=\"wide\"><port>2</port></node></server>")), errc::layering_violation, "'cluster/server/node'");

    std::vector<schema_element> elements = server_elements();
    elements.push_back(element("extend", anchor::keyspace("cluster/server/node")));
    CHECK(outcome_of(sealed_space(elements), "<server><node><port>2</port><extend>x</extend></node></server>") == "loaded cluster/server/node[0]/extend=x cluster/server/node[0]/port=2");
}
