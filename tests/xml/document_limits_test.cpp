#include "xml/empty_container_support.h"
#include "xml/document_rendering_test_support.h"

#include "known_failing/load_test_support.h"

#include "nucleus/format.h"
#include "nucleus/config_space.h"

#include "nucleus/xml/xml_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>

using namespace nucleus;
using namespace nucleus::document_rendering_test;
using empty_container_test::marking_source;
using known_failing::load_values;

namespace {

constexpr std::size_t longest = 4096;

const std::string too_deep = "nest deeper than the 64 levels that the reader takes";
const std::string too_long = "is longer than the 4096 characters that the reader takes";

std::string nested_path(std::size_t segments)
{
    std::string path = "a";
    for(std::size_t i = 1; i < segments; ++i)
        path += "/a";
    return path;
}

std::string nested_document(std::size_t elements)
{
    std::string text = "1";
    for(std::size_t i = 0; i < elements; ++i)
        text.insert(0, "<a>").append("</a>");
    return text;
}

config_space nested_space(std::size_t segments, std::vector<schema_element> elements = {})
{
    elements.insert(elements.begin(), element("a", anchor::root()));
    for(std::size_t i = 1; i < segments; ++i)
        elements.push_back(element("a", anchor::keyspace(nested_path(i))));
    return sealed_space(elements);
}

// The text that makes a path of `length` characters in place of the `~` in `frame`.
std::string filling(const std::string &frame, std::size_t length)
{
    return std::string(length + 1 - frame.size(), 'k');
}

config_space keyed_space()
{
    const anchor server = anchor::keyspace("cluster/server");
    return sealed_space({element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server),
                         element("address", server), element("zone_id", server)});
}

}

TEST_CASE("an element is written as deep as the reader takes it", "[xml][emit][depth]")
{
    check_reloads(blind({{nested_path(66), "1"}}), {{nested_path(66), "1"}});
    check_refused(blind({{nested_path(67), "1"}}), "key '" + nested_path(67) + "': its elements " + too_deep);
    check_unreadable(nested_document(67), "exceeds the depth cap (64)");

    check_reloads(blind({{nested_path(65), "1"}}, "site"), {{nested_path(65), "1"}}, "site");
    check_refused(blind({{nested_path(66), "1"}}, "site"), too_deep);
    check_unreadable("<site>" + nested_document(66) + "</site>", "exceeds the depth cap (64)", "site");
}

TEST_CASE("the schema does not lift the depth, in a document or in a template", "[xml][emit][depth][template]")
{
    const config_space fits   = nested_space(66);
    const config_space deeper = nested_space(67);
    check_reloads(xml::render_document(checked_config({{nested_path(66), "1"}}), fits), {{nested_path(66), "1"}}, "", fits);
    check_refused(xml::render_document(checked_config({{nested_path(67), "1"}}), deeper), too_deep);
    CHECK(xml::render_template(fits));
    check_refused(xml::render_template(fits, "site"), too_deep);
    check_refused(xml::render_template(deeper), too_deep);
}

TEST_CASE("a path is written as long as the reader takes it", "[xml][emit][path_length]")
{
    for(const std::string letter : {"a", "\xC3\xA9"})
    {
        std::string name;
        for(std::size_t i = 0; i < longest - 2; ++i)
            name += letter;
        const std::string more = name + letter;
        check_reloads(blind({{"r/" + name, "1"}}), {{"r/" + name, "1"}});
        check_refused(blind({{"r/" + more, "1"}}), nucleus::format("key 'r/{}': its path {}", more, too_long));
        check_unreadable(nucleus::format("<r><{0}>1</{0}></r>", more), "exceeds the length cap (4096 characters)");
        check_reloads(blind({{"r/" + name, "1"}}, "site"), {{"r/" + name, "1"}}, "site");
        check_refused(blind({{"r/" + more, "1"}}, "site"), too_long);
        CHECK(xml::render_template(sealed_space({element("r", anchor::root()), element(name, anchor::keyspace("r"))})));
        check_refused(xml::render_template(sealed_space({element("r", anchor::root()), element(more, anchor::keyspace("r"))})), too_long);
    }
}

TEST_CASE("an ordinal counts in a path, except the one of the element itself", "[xml][emit][path_length]")
{
    const std::string  name  = filling("r/~", longest);
    const config_space list  = sealed_space({element("r", anchor::root()), repeated_element(name, anchor::keyspace("r"))});
    const std::string  field = filling("r/node[0]/~", longest);
    const config_space nodes = sealed_space({element("r", anchor::root()), repeated_element("node", anchor::keyspace("r")), element(field, anchor::keyspace("r/node"))});
    check_reloads(blind({{"r/" + name + "[0]", "1"}}), {{"r/" + name + "[0]", "1"}}, "", list);
    check_refused(blind({{"r/" + name + "k[0]", "1"}}), too_long);
    check_reloads(blind({{"r/node[0]/" + field, "1"}}), {{"r/node[0]/" + field, "1"}}, "", nodes);
    check_refused(blind({{"r/node[0]/" + field + "k", "1"}}), too_long);
}

TEST_CASE("the text of a key counts in every path of its instance", "[xml][emit][path_length]")
{
    // Longer than the name of the key, one sorted in front of it and one behind.
    for(const std::string field : {"address", "zone_id"})
    {
        CAPTURE(field);
        const std::string path     = "cluster/server/" + field;
        const std::string fits     = filling("cluster/server/~/" + field, longest);
        const auto        rendered = [&path](const std::string &key)
        { return xml::render_document(checked_config({{"cluster/server/name", key}, {path, "1"}}), keyed_space()); };
        check_reloads(rendered(fits), {{"cluster/server/name", fits}, {path, "1"}}, "", keyed_space());
        check_refused(rendered(fits + "k"), nucleus::format("key '{}': its path {}", path, too_long));
        check_unreadable(nucleus::format(R"(<cluster><server name="{0}k"><{1}>1</{1}></server></cluster>)", fits, field), "exceeds the length cap (4096 characters)", "", keyed_space());
    }
    const std::string alone = filling("cluster/server/~/name", longest);
    check_reloads(xml::render_document(checked_config({{"cluster/server/name", alone}}), keyed_space()), {{"cluster/server/name", alone}}, "", keyed_space());
    check_refused(xml::render_document(checked_config({{"cluster/server/name", alone + "k"}}), keyed_space()), too_long);
}

TEST_CASE("the text of a key counts without a schema where a load tells which field is the key", "[xml][emit][path_length]")
{
    const std::string fits    = filling("cluster/server/~/address", longest);
    const auto        written = [](const std::string &key)
    { return xml::render_document_schema_blind(*load_values(keyed_space(), {{"cluster/server/" + key + "/name", key}, {"cluster/server/" + key + "/address", "1"}})); };
    check_reloads(written(fits), {{"cluster/server/name", fits}, {"cluster/server/address", "1"}}, "", keyed_space());
    check_refused(written(fits + "k"), "key 'cluster/server/address': its path " + too_long);
    const auto unwritten = [](const std::string &key)
    { return xml::render_document_schema_blind(*load_values(keyed_space(), {{"cluster/server/" + key + "/address", "1"}})); };
    check_reloads(unwritten(fits), {{"cluster/server/name", fits}, {"cluster/server/address", "1"}}, "", keyed_space());
    check_refused(unwritten(fits + "k"), "key 'cluster/server/address': its path " + too_long);
}

// The reader judges the depth of a container, and not that of a leaf.
TEST_CASE("an empty container is written as deep as the reader takes it", "[xml][emit][depth][structural]")
{
    const config_space space   = nested_space(67, {element("z", anchor::keyspace("a"))});
    const auto         written = [&space](std::size_t segments, const std::string &space_name)
    { return xml::render_document(*load_config(space, source_stack{runtime_source({{"a/z", "1"}}), marking_source{{nested_path(segments)}}}), space, space_name); };
    for(const std::string space_name : {"", "site"})
    {
        const std::size_t deepest = space_name.empty() ? 65 : 64;
        check_reloads(written(deepest, space_name), {{"a/z", "1"}}, space_name, space);
        check_refused(written(deepest + 1, space_name), "key '" + nested_path(deepest + 1) + "': its elements " + too_deep);
    }
}

TEST_CASE("an empty container is written with a path as long as the reader takes it", "[xml][emit][path_length][structural]")
{
    const std::string name = filling("r/~", longest);
    for(const std::string &each : {name, name + "k"})
    {
        const config_space space = sealed_space({element("r", anchor::root()), element(each, anchor::keyspace("r")), element("x", anchor::keyspace("r/" + each)), element("z", anchor::keyspace("r"))});
        const rendering    text  = xml::render_document(*load_config(space, source_stack{runtime_source({{"r/z", "1"}}), marking_source{{"r/" + each}}}), space);
        if(each == name)
            check_reloads(text, {{"r/z", "1"}}, "", space);
        else
            check_refused(text, nucleus::format("key 'r/{}': its path {}", each, too_long));
    }
}
