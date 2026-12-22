#include "xml/empty_container_support.h"

#include "known_failing/load_test_support.h"

#include "nucleus/strain_scope.h"
#include "nucleus/config_space.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/constraint_group.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <array>
#include <string>
#include <vector>
#include <cstddef>

using namespace nucleus;
using namespace nucleus::known_failing;
using namespace nucleus::empty_container_test;

namespace {

constexpr std::array<strain_scope_policy, 3> policies{strain_scope_policy::file_level, strain_scope_policy::space_open_container_closed,
                                                      strain_scope_policy::container_open_until_next_strain};

const std::string node_zero = "cluster/server/node[0]";
const std::string h_one     = "loaded cluster/server/name=a cluster/server/node[0]/h=1";
const std::string port_nine = "loaded cluster/server/name=a cluster/server/node[0]/port=9";
const std::string mark      = "<node><tls/><h>1</h></node>";

// The verdicts follow the order of `policies`; a document of a chain is named d<position>.xml.
struct row
{
    std::vector<std::string>   documents;
    std::array<std::string, 3> verdicts;
};

// cluster / server (keyed by name) / node[] / {h, port, tls / ca, plain / u}
config_space keyed_nodes(const groups &extra)
{
    const anchor         server = anchor::keyspace("cluster/server");
    const anchor         node   = anchor::keyspace("cluster/server/node");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server),
                                      repeated_element("node", server), element("h", node), element("port", node), element("tls", node),
                                      element("ca", anchor::keyspace("cluster/server/node/tls")), element("plain", node), element("u", anchor::keyspace("cluster/server/node/plain"))})
        REQUIRE(builder.register_element(each));
    extra(builder);
    return builder_result_test::built(builder);
}

config_space credentials(group_bound bound)
{
    return keyed_nodes(bounded(bound, 1, anchor::keyspace("cluster/server/node")));
}

std::string extending(const std::string &base, const std::string &extend, const std::string &content)
{
    return "<cluster inherit=\"" + base + "\"><server name=\"a\" extend=\"" + extend + "\">" + content + "</server></cluster>";
}

source_handle document(const std::string &text)
{
    return source_handle(xml_source::from(xml_source_options::of_string(text)));
}

load_result load_stack(const config_space &space, const std::vector<std::string> &documents, strain_scope_policy scope)
{
    source_stack stack;
    for(const std::string &text : documents)
        stack.push_back(document(text));
    return load_config(space, stack, {.selection = "a", .scope = scope});
}

load_result load_chain(const config_space &space, const std::vector<std::string> &documents, strain_scope_policy scope)
{
    std::map<std::string, std::string> named;
    for(std::size_t at = 0; at < documents.size(); ++at)
        named["d" + std::to_string(at) + ".xml"] = documents[at];
    load_options options{.selection = "a", .scope = scope};
    options.document_paths = {"d" + std::to_string(documents.size() - 1) + ".xml"};
    options.make_document  = [named](const std::string &path)
    { return document(named.at(path)); };
    source_stack stack;
    return load_config(space, stack, options);
}

void check_rows(const config_space &space, const std::vector<row> &rows, bool chained)
{
    for(const row &each : rows)
        for(std::size_t at = 0; at < policies.size(); ++at)
        {
            CAPTURE(each.documents, policies[at]);
            CHECK(outcome_with_reason(chained ? load_chain(space, each.documents, policies[at]) : load_stack(space, each.documents, policies[at])) == each.verdicts[at]);
        }
}

}

TEST_CASE("an earlier empty element survives a later source that the scope keeps out", "[xml][structural][scope]")
{
    const std::string mark_first  = in_server("<node><tls/><port>9</port></node>", "a");
    const std::string value_first = in_server("<node><port>9</port><tls/></node>", "a");
    const std::string mark_only   = in_server("<node><tls/></node>", "a");
    const std::string value_only  = in_server("<node><port>9</port></node>", "a");
    const std::string lower       = in_server(mark, "a");
    check_rows(credentials(group_bound::at_least),
               {{{lower, mark_first}, {h_one, h_one, port_nine}},
                {{lower, value_first}, {h_one, h_one, port_nine}},
                {{lower, mark_only}, {h_one, h_one, h_one}},
                {{lower, value_only}, {h_one, h_one, refused_group(node_zero, "at least", 0, "none")}}},
               false);

    const std::string both = in_server("<node><tls/><plain/><h>1</h></node>", "a");
    const std::string two  = refused_group(node_zero, "exactly", 2, "'tls', 'plain'");
    check_rows(credentials(group_bound::exactly),
               {{{both, mark_first}, {two, two, port_nine}},
                {{both, value_first}, {two, two, port_nine}},
                {{both, mark_only}, {two, two, two}},
                {{both, value_only}, {two, two, refused_group(node_zero, "exactly", 0, "none")}}},
               false);
}

TEST_CASE("an inherit chain keeps an earlier empty element under a document that the scope keeps out", "[xml][structural][scope]")
{
    const std::string base = in_server(mark, "a");
    check_rows(credentials(group_bound::at_least),
               {{{base, extending("d0.xml", "narrow", "<node><tls/></node>")}, {h_one, h_one, h_one}},
                {{base, extending("d0.xml", "narrow", "<node><tls/><port>9</port></node>")}, {h_one, h_one, port_nine}},
                {{base, extending("d0.xml", "wide", "<node><tls/></node>")}, {h_one, h_one, h_one}},
                {{base, extending("d0.xml", "wide", "<node><tls/><port>9</port></node>")}, {port_nine, port_nine, port_nine}}},
               true);

    const std::string anonymous = "<cluster><server name=\"a\"><node><port>1</port></node></server><server><node><tls/><h>1</h></node></server></cluster>";
    const std::string refused   = refused_group(node_zero, "at least", 0, "none");
    const std::string own       = "loaded cluster/server/name=a cluster/server/node[0]/port=1";
    const std::string seven     = "loaded cluster/server/name=a cluster/server/node[0]/port=7";
    check_rows(credentials(group_bound::at_least),
               {{{anonymous, "<cluster inherit=\"d0.xml\"><server><node><tls/></node></server></cluster>"}, {refused, own, own}},
                {{anonymous, "<cluster inherit=\"d0.xml\"><server><node><tls/><port>7</port></node></server></cluster>"}, {refused, seven, seven}}},
               true);
}

TEST_CASE("an empty element replaces nothing for the scope", "[xml][structural][scope]")
{
    const std::string introduces_b = "<cluster><server name=\"b\"><node><h>2</h><tls/></node></server><server name=\"a\"><node><port>9</port></node></server></cluster>";
    check_rows(credentials(group_bound::at_least), {{{in_server(mark, "a"), in_server("<node><tls/></node>", "a"), introduces_b}, {h_one, h_one, h_one}}}, false);

    const std::string ca = "loaded cluster/server/name=a cluster/server/node[0]/tls/ca=c";
    check_rows(keyed_nodes([](config_space_builder &) {}),
               {{{in_server("<node><tls><ca>c</ca></tls></node>", "a"), extending("d0.xml", "narrow", "<node><tls/><port>3</port></node>"),
                  extending("d1.xml", "wide", "<node><tls/></node>")},
                 {ca, ca, "loaded cluster/server/name=a cluster/server/node[0]/port=3"}}},
               true);
}
