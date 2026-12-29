#include "xml/document_rendering_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/xml/xml_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>

using namespace nucleus;
using namespace nucleus::document_rendering_test;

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
        text = "<a>" + text + "</a>";
    return text;
}

config_space nested_space(std::size_t segments)
{
    std::vector<schema_element> elements{element("a", anchor::root())};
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
    const config_space fits = nested_space(66), deeper = nested_space(67);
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
        check_refused(blind({{"r/" + more, "1"}}), "key 'r/" + more + "': its path " + too_long);
        check_unreadable("<r><" + more + ">1</" + more + "></r>", "exceeds the length cap (4096 characters)");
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
        check_refused(rendered(fits + "k"), "key '" + path + "': its path " + too_long);
        check_unreadable("<cluster><server name=\"" + fits + "k\"><" + field + ">1</" + field + "></server></cluster>", "exceeds the length cap (4096 characters)", "", keyed_space());
    }
    const std::string alone = filling("cluster/server/~/name", longest);
    check_reloads(xml::render_document(checked_config({{"cluster/server/name", alone}}), keyed_space()), {{"cluster/server/name", alone}}, "", keyed_space());
    check_refused(xml::render_document(checked_config({{"cluster/server/name", alone + "k"}}), keyed_space()), too_long);
}
