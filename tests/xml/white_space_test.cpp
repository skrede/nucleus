#include "xml/persist_artifact.h"
#include "xml/persist_test_support.h"
#include "xml/document_checks_support.h"

#include "known_failing/load_test_support.h"
#include "known_failing/document_test_support.h"

#include "known_failing/xml/entry_points.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;
using namespace nucleus::document_checks_test;
using xml_persist_test::temporary_artifact;

namespace {

config_space cluster_space()
{
    const anchor cluster = anchor::keyspace("cluster");
    const anchor server  = anchor::keyspace("cluster/server");
    return sealed_space({element("cluster", anchor::root()), element("host", cluster),
                         element("tls", cluster), element("cert", anchor::keyspace("cluster/tls")),
                         repeated_element("node", cluster), element("port", anchor::keyspace("cluster/node")),
                         element("server", cluster), primary_key_element("name", server), element("port", server)});
}

// The fields of the root `server`, which holds a primary key or not, and which is a segment of its own without a space name.
config_space root_space(bool keyed, bool named)
{
    const anchor                at = named ? anchor::root() : anchor::keyspace("server");
    std::vector<schema_element> elements{element("host", at), keyed ? primary_key_element("name", at) : element("name", at)};
    if(!named)
        elements.insert(elements.begin(), element("server", anchor::root()));
    return sealed_space(elements);
}

std::string loaded_as_server(const config_space &space, xml_source_options options)
{
    xml_source source = xml_source::from(std::move(options));
    source.with_space_name("server");
    return outcome_with_reason(load_config(space, source_stack{std::move(source)}));
}

std::vector<std::string> named_outcomes(const config_space &space, const std::string &text)
{
    expected<temporary_artifact, std::string> file = temporary_artifact::claim("server.xml");
    REQUIRE(file);
    xml_persist_test::write_text(*file, text);
    std::vector<std::string> results{loaded_as_server(space, xml_source_options::of_string(text)),
                                     loaded_as_server(space, xml_source_options::of_file(file->file().string()))};
    xml_persist_test::check_step(file->clean_up());
    return results;
}

void check_malformed(const std::string &content, const std::string &message_end)
{
    const std::string text = "<cluster>" + content + "</cluster>";
    CAPTURE(text);
    check_refusal(load_document(cluster_space(), text), message_end);
    check_refusal(load_file(cluster_space(), text), message_end);
}

void check_no_value(const std::string &content)
{
    const std::string text = "<cluster>" + content + "</cluster>";
    for(const load_result &result : {load_document(cluster_space(), text), load_file(cluster_space(), text)})
    {
        CAPTURE(text, outcome_with_reason(result));
        REQUIRE_FALSE(result);
        CHECK(result.error().code == errc::schema_violation);
        CHECK(result.error().message.find("path 'cluster/tls' names a container, which carries no value of its own") != std::string::npos);
    }
}

}

TEST_CASE("white space alone between two pieces of a value is part of it", "[xml][white_space]")
{
    check_loaded(server_with("x<!-- c --> <!-- d -->y"), "x y");
    check_loaded(server_with("x<?p?>\r\n<!-- d -->\t<!-- e -->y"), "x\n\ty");
    check_loaded(server_with("x<!-- c --> <![CDATA[]]>"), "x ");
    check_loaded(server_with("<![CDATA[]]> <![CDATA[]]>"), " ");
    check_loaded(server_with("&#32;<!-- c --> <!-- d -->&#32;"), "   ");
}

TEST_CASE("white space alone before the first and behind the last piece of a value is dropped", "[xml][white_space]")
{
    for(const std::string text : {"<host>   </host>", "<host> <!-- c --> </host>", "<host/>"})
        check_loaded("<server>" + text + "</server>", "");
    check_loaded(server_with(" <!-- c -->x<!-- d --> "), "x");
    check_loaded(server_with(" <!-- c --> <?p?>\n<!-- d -->x<!-- e -->\t<!-- f --> "), "x");
}

TEST_CASE("a key given by a child keeps the white space between its pieces", "[xml][white_space]")
{
    const std::string  text     = "<cluster><server> <name> <!-- b -->a<!-- c --> <!-- d -->b</name> <port>1</port> </server></cluster>";
    const load_options selected = {.selection = "a b"};
    CHECK(outcomes(cluster_space(), text, selected) == std::vector<std::string>(2, "loaded cluster/server/name=a b cluster/server/port=1"));
}

TEST_CASE("white space from a reference or a CDATA section is a value, which a container refuses", "[xml][white_space]")
{
    for(const std::string space : {"&#32;", "<![CDATA[ ]]>", " <!-- c -->&#x9; "})
    {
        check_no_value("<tls>" + space + "</tls>");
        check_malformed("<tls cert=\"c\">" + space + "</tls>",
                        "element 'tls' mixes character data with attributes; mixed content is not a supported configuration shape, at line 1, column 10");
        check_malformed(" " + space + "<host>a</host>",
                        "element 'cluster' mixes character data with child elements; mixed content is not a supported configuration shape, at line 1, column 1");
        check_malformed("<node>" + space + "</node>", "element 'cluster/node[0]' is a declared container but carries only character data, at line 1, column 10");
    }
    check_malformed("<node> </node>", "the repeated element 'cluster/node[0]' is empty, at line 1, column 10");
    CHECK(named_outcomes(root_space(false, true), "<server>&#32;</server>") ==
          std::vector<std::string>(2, "malformed_source: source 'stack[0]': xml source: named-space root element 'server' carries character data with no representable key, at line 1, column 1"));
}

TEST_CASE("white space between elements is formatting whatever the root is", "[xml][white_space]")
{
    const std::string text = "\n<server>\n  <host>a</host>\n\t<!-- c -->\r\n</server>\n<!-- d -->\n";
    for(const bool keyed : {false, true})
    {
        CAPTURE(keyed);
        CHECK(outcomes(root_space(keyed, false), text) == std::vector<std::string>(2, "loaded server/host=a"));
        CHECK(named_outcomes(root_space(keyed, true), text) == std::vector<std::string>(2, "loaded host=a"));
    }
}

TEST_CASE("a '<' that ends the document is refused at its place", "[xml][white_space]")
{
    const std::string stray = "xml source: failed to parse input: Could not determine tag type, at ";
    check_refused("<a>x</a><", stray + "line 1, column 9");
    check_refused("<a>x</a>  <", stray + "line 1, column 11");
    check_refused("<a>x</a>\n<", stray + "line 2, column 1");
    check_refused("<a/><!-- c --> <", stray + "line 1, column 16");
    check_refused("  <", stray + "line 1, column 3");
    check_refused(encoded(std::u16string(u"\uFEFF<a>x</a>  <"), false), stray + "line 1, column 11");
}
