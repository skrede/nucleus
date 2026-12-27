#include "xml/empty_container_support.h"

#include "known_failing/load_test_support.h"
#include "known_failing/document_test_support.h"

#include "nucleus/strain_scope.h"
#include "nucleus/config_space.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/constraint_group.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace nucleus;
using namespace nucleus::known_failing;
using namespace nucleus::empty_container_test;

namespace {

const anchor below_node = anchor::keyspace("cluster/node");

std::string stacked(const config_space &space, const std::string &below, const std::string &above, const load_options &options = {})
{
    return outcome_with_reason(load_config(space, source_stack{xml_source::from(xml_source_options::of_string(below)), xml_source::from(xml_source_options::of_string(above))}, options));
}

std::string in_cluster(const std::string &content)
{
    return "<cluster>" + content + "</cluster>";
}

// cluster / node[] / {port, auth / user}
config_space nodes()
{
    return sealed_space({element("cluster", anchor::root()), repeated_element("node", anchor::keyspace("cluster")), element("port", below_node), element("auth", below_node),
                         element("user", anchor::keyspace("cluster/node/auth"))});
}

}

TEST_CASE("a repeated instance that holds only empty container elements replaces no earlier instance", "[xml][structural][layer]")
{
    const config_space space = nodes();
    const std::string  two   = in_cluster("<node><port>1</port></node><node><port>2</port></node>");
    const auto         over  = [&space, &two](const std::string &above)
    { return stacked(space, two, in_cluster(above)); };
    CHECK(over("<node><auth/></node>") == "loaded cluster/node[0]/port=1 cluster/node[1]/port=2");
    CHECK(over("<node><auth></auth></node>") == "loaded cluster/node[0]/port=1 cluster/node[1]/port=2");
    CHECK(over("<node><auth><user>u</user></auth></node>") == "loaded cluster/node[0]/auth/user=u cluster/node[1]/port=2");
    for(const std::string empty : {"<node></node>", "<node/><node><auth/></node>"})
        CHECK(over(empty) == "malformed_source: source 'stack[1]': the repeated element 'cluster/node[0]' is empty, at line 1, column 10");
    CHECK(stacked(space, in_cluster("<node><port>1</port></node>"), in_cluster("<node><auth/></node><node><port>7</port></node>")) ==
          "loaded cluster/node[0]/port=1 cluster/node[1]/port=7");
}

TEST_CASE("an instance that holds a value beside an empty container element replaces the earlier instance whole", "[xml][structural][layer]")
{
    const config_space space = nodes();
    const std::string  two   = in_cluster("<node><port>1</port><auth><user>u</user></auth></node><node><port>2</port></node>");
    CHECK(stacked(space, two, in_cluster("<node><auth/><port>9</port></node>")) == "loaded cluster/node[0]/port=9 cluster/node[1]/port=2");
    CHECK(stacked(space, two, in_cluster("<node><port>9</port><auth/></node>")) == "loaded cluster/node[0]/port=9 cluster/node[1]/port=2");
    CHECK(stacked(space, two, in_cluster("<node><auth/></node><node><auth/><port>8</port></node>")) ==
          "loaded cluster/node[0]/auth/user=u cluster/node[0]/port=1 cluster/node[1]/port=8");
}

TEST_CASE("an instance of only empty container elements keeps a nested and a keyed earlier instance", "[xml][structural][layer]")
{
    const anchor       below_route = anchor::keyspace("cluster/node/route");
    const config_space nested      = sealed_space({element("cluster", anchor::root()), repeated_element("node", anchor::keyspace("cluster")), element("port", below_node),
                                                   repeated_element("route", below_node), element("path", below_route), element("auth", below_route),
                                                   element("user", anchor::keyspace("cluster/node/route/auth"))});
    CHECK(stacked(nested, in_cluster("<node><port>1</port><route><path>p</path></route></node>"), in_cluster("<node><route><auth/></route></node>")) ==
          "loaded cluster/node[0]/port=1 cluster/node[0]/route[0]/path=p");

    const anchor       below_server = anchor::keyspace("cluster/server");
    const config_space keyed        = sealed_space({element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", below_server),
                                                    repeated_element("node", below_server), element("port", anchor::keyspace("cluster/server/node")),
                                                    element("auth", anchor::keyspace("cluster/server/node")), element("user", anchor::keyspace("cluster/server/node/auth"))});
    for(const strain_scope_policy scope :
        {strain_scope_policy::file_level, strain_scope_policy::space_open_container_closed, strain_scope_policy::container_open_until_next_strain})
    {
        CAPTURE(scope);
        CHECK(stacked(keyed, "<cluster><server name='a'><node><port>1</port></node></server></cluster>", "<cluster><server name='a'><node><auth/></node></server></cluster>",
                      {.selection = "a", .scope = scope}) == "loaded cluster/server/name=a cluster/server/node[0]/port=1");
    }
}

TEST_CASE("an empty container element of a later source is present beside the content of an earlier one", "[xml][structural][group]")
{
    const config_space flat = servers(bounded(group_bound::exactly, 1));
    CHECK(stacked(flat, in_server("<auth><plain><user>u</user></plain></auth>"), in_server("<auth><tls/></auth>")) ==
          refused_group("cluster/server/auth", "exactly", 2, "'tls', 'plain'"));

    const config_space nodes = servers(bounded(group_bound::exactly, 1, anchor::keyspace("cluster/server/node")));
    const std::string  tls   = in_server("<node><tls><ca>c</ca></tls></node>");
    CHECK(outcome_with_reason(load_document(nodes, in_server("<node><tls/></node><node><plain><user>u</user></plain></node>"))) == "loaded cluster/server/node[1]/plain/user=u");
    CHECK(stacked(nodes, tls, in_server("<node><plain/></node>")) == refused_group("cluster/server/node[0]", "exactly", 2, "'tls', 'plain'"));
    CHECK(stacked(nodes, tls, in_server("<node><tls/></node>")) == "loaded cluster/server/node[0]/tls/ca=c");
}
