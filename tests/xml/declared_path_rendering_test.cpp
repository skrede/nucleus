#include "xml/document_rendering_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/xml/xml_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::document_rendering_test;

namespace {

config_space space_of(const std::vector<schema_element> &elements, const std::vector<std::string> &paths)
{
    config_space_builder builder;
    for(const schema_element &each : elements)
        REQUIRE(builder.register_element(each));
    for(const std::string &path : paths)
        REQUIRE(builder.register_schema(path));
    return builder_result_test::built(builder);
}

schema_element cluster()
{
    return element("cluster", anchor::root());
}

schema_element in_cluster(const std::string &name)
{
    return element(name, anchor::keyspace("cluster"));
}

config_space keyed_nodes()
{
    return space_of({cluster(), in_cluster("server"), primary_key_element("name", anchor::keyspace("cluster/server")), repeated_element("node", anchor::keyspace("cluster/server"))},
                    {"cluster/server/node/port", "cluster/server/auth/token"});
}

void check_round_trip(const config_space &space, const std::string &document, const std::string &expected, const load_options &options = {})
{
    CAPTURE(document);
    const load_result first = loaded(document, "", space, options);
    REQUIRE(outcome(first) == expected);
    for(const std::string name : {"", "site"})
    {
        const rendering rendered = xml::render_document(*first, space, name);
        INFO((rendered ? *rendered : rendered.error().message));
        REQUIRE(rendered);
        CHECK(outcome(loaded(*rendered, name, space, options)) == expected);
    }
}

}

TEST_CASE("a repeated container whose only child is declared by path is written and read back", "[xml][emit][path_declared]")
{
    const config_space space = space_of({cluster(), repeated_element("node", anchor::keyspace("cluster"))}, {"cluster/node/port"});
    check_round_trip(space, "<cluster><node><port>1</port></node><node><port>2</port></node></cluster>", "loaded cluster/node[0]/port=1 cluster/node[1]/port=2");
    check_round_trip(space, "<cluster><node port='1'/></cluster>", "loaded cluster/node[0]/port=1");
}

TEST_CASE("a selected instance keeps what its schema declares by path", "[xml][emit][path_declared]")
{
    const std::string document = "<cluster><server name='a'><auth token='t'/><node port='1'/><node port='2'/></server><server name='b'><node port='3'/></server></cluster>";
    check_round_trip(keyed_nodes(), document, "loaded cluster/server/auth/token=t cluster/server/name=a cluster/server/node[0]/port=1 cluster/server/node[1]/port=2", {.selection = "a"});
    check_round_trip(keyed_nodes(), document, "loaded cluster/server/name=b cluster/server/node[0]/port=3", {.selection = "b"});
}

TEST_CASE("a keyed container whose only child beside the key is declared by path is written and read back", "[xml][emit][path_declared]")
{
    const config_space space = space_of({cluster(), in_cluster("server"), primary_key_element("name", anchor::keyspace("cluster/server"))}, {"cluster/server/port"});
    check_round_trip(space, "<cluster><server name='a' port='1'/><server name='b' port='2'/></cluster>", "loaded cluster/server/name=b cluster/server/port=2", {.selection = "b"});
}

TEST_CASE("a path declares every element that leads to it", "[xml][emit][path_declared]")
{
    const config_space space = space_of({}, {"cluster/x/y/z"});
    check_round_trip(space, "<cluster><x><y><z>3</z></y></x></cluster>", "loaded cluster/x/y/z=3");
}

TEST_CASE("an element that is declared by path too stays repeated or a key", "[xml][emit][path_declared]")
{
    const config_space space = space_of({cluster(), repeated_element("tag", anchor::keyspace("cluster")), in_cluster("server"), primary_key_element("name", anchor::keyspace("cluster/server"))},
                                        {"cluster/tag", "cluster/server", "cluster/server/name"});
    check_round_trip(space, "<cluster><tag>x</tag><tag>y</tag><server name='a'/></cluster>", "loaded cluster/server/name=a cluster/tag[0]=x cluster/tag[1]=y");
    const rendering rendered = xml::render_document(checked_config({{"cluster/server/name", "a"}}), space);
    REQUIRE(rendered);
    CHECK(rendered->find("<server name=\"a\"") != std::string::npos);
    check_refused(xml::render_document(checked_config({{"cluster/tag", "x"}}), space), "repeated schema path 'cluster/tag' lacks a concrete ordinal");
}

TEST_CASE("a path that nothing declares is no part of a document", "[xml][emit][path_declared]")
{
    const config_space space = space_of({cluster()}, {"cluster/x/y/z"});
    check_refused(xml::render_document(checked_config({{"cluster/x/other", "1"}}), space), "unknown schema path 'cluster/x/other'");
    check_refused(xml::render_document(checked_config({{"cluster/x/y/z/deeper", "1"}}), space), "unknown schema path 'cluster/x/y/z/deeper'");
    check_refused(xml::render_document(checked_config({{"cluster/x/y[0]/z", "1"}}), space), "ordinal appears on non-repeated schema path 'cluster/x/y'");
    check_refused(xml::render_document(checked_config({{"cluster/x/y", "1"}}), space), "schema path 'cluster/x/y' is structural");
}

TEST_CASE("a template lists the paths beside the elements and loads empty", "[xml][emit][template][path_declared]")
{
    const config_space space    = space_of({cluster(), in_cluster("auth"), in_cluster("port")}, {"cluster/auth/token", "cluster/x/y/z", "cluster/label"});
    const rendering    rendered = xml::render_template(space);
    REQUIRE(rendered);
    CHECK(outcome(loaded(*rendered, "", space)) == "loaded cluster/auth/token= cluster/label= cluster/port= cluster/x/y/z=");
}

TEST_CASE("a template keeps the allowed values of an element beside a path", "[xml][emit][template][path_declared]")
{
    const config_space space    = space_of({cluster(), enum_element("mode", anchor::keyspace("cluster"), {"on", "off"})}, {"cluster/mode", "cluster/label"});
    const rendering    rendered = xml::render_template(space);
    REQUIRE(rendered);
    CHECK(outcome(loaded(*rendered)) == "loaded cluster/label= cluster/mode/allowed=on|off");
}

TEST_CASE("a path that is no XML name is refused in a template and in a document", "[xml][emit][template][path_declared]")
{
    // A multiplication sign is a letter to the schema and none to XML.
    const std::string sign = "\xC3\x97";
    for(const std::string &path : {"cluster/" + sign, "cluster/" + sign + "/port"})
    {
        CAPTURE(path);
        const config_space space = space_of({cluster(), in_cluster("port")}, {path});
        check_refused(xml::render_template(space), "segment '" + sign + "' is not a valid XML name");
        check_refused(xml::render_document(checked_config({{path, "1"}}), space), "segment '" + sign + "' is not a valid XML name");
        CHECK(xml::render_document(checked_config({{"cluster/port", "1"}}), space));
    }
}
