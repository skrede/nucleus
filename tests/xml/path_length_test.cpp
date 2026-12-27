#include "known_failing/load_test_support.h"
#include "known_failing/document_test_support.h"

#include "known_failing/xml/entry_points.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/config_source/config_source.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

constexpr std::size_t longest = 4096;

const std::string too_long = "a key path exceeds the length cap (4096 characters), at ";

// The name that makes a path of `length` characters behind `prefix`.
std::string name_behind(const std::string &prefix, std::size_t length)
{
    return std::string(length - prefix.size(), 'a');
}

std::string leaf(const std::string &name)
{
    return "<" + name + ">1</" + name + ">";
}

// The leaves stay out, since they would fill the report of a failure.
std::string verdict(const load_result &result)
{
    return result ? "loaded" : outcome_with_reason(result);
}

void check_loaded(const std::string &text, const config_space &space = sealed_space({}))
{
    CHECK(verdict(load_document(space, text)) == "loaded");
    CHECK(verdict(load_file(space, text)) == "loaded");
}

void check_refused(const std::string &text, const std::string &place, const config_space &space = sealed_space({}))
{
    const std::string refusal = "malformed_source: source 'stack[0]': " + too_long + place;
    CHECK(verdict(load_document(space, text)) == refusal);
    CHECK(verdict(load_file(space, text)) == refusal);
}

config_space keyed_space()
{
    return sealed_space({element("cluster", anchor::root()),
                         element("server", anchor::keyspace("cluster")),
                         primary_key_element("name", anchor::keyspace("cluster/server")),
                         element("hosts", anchor::keyspace("cluster/server"))});
}

std::string pulled_in_named_space(const std::string &root, const std::string &content)
{
    xml_source source = xml_source::from(xml_source_options::of_string("<" + root + ">\n" + content + "</" + root + ">"));
    source.with_space_name(root);
    const config_source_result pulled = source.pull();
    return pulled ? "loaded" : pulled.error().message;
}

}

TEST_CASE("the path of a root, a leaf or an attribute has at most 4096 characters", "[xml][path_length]")
{
    const std::string fits = name_behind("", longest);
    check_loaded(leaf(fits));
    check_refused("\n" + leaf(fits + "a"), "line 2, column 1");

    const std::string below = name_behind("r/", longest);
    check_loaded("<r>" + leaf(below) + "</r>");
    check_refused("<r>" + leaf(below + "a") + "</r>", "line 1, column 4");
    check_loaded("<r><" + below + "/></r>");
    check_refused("<r><" + below + "a/></r>", "line 1, column 4");
    check_loaded("<r " + below + "=\"1\"/>");
    check_refused("\n<r " + below + "a=\"1\"/>", "line 2, column 1");
}

TEST_CASE("the path of an empty container has at most 4096 characters", "[xml][path_length]")
{
    const std::string fits     = name_behind("r/", longest);
    const auto        space_of = [](const std::string &name)
    { return sealed_space({element("r", anchor::root()), element(name, anchor::keyspace("r")), element("x", anchor::keyspace("r/" + name))}); };
    check_loaded("<r><" + fits + "/></r>", space_of(fits));
    check_refused("<r><" + fits + "a/></r>", "line 1, column 4", space_of(fits + "a"));
}

TEST_CASE("the ordinal of a repeated instance counts", "[xml][path_length]")
{
    const std::string  fits  = name_behind("r/node[9]/", longest);
    const config_space space = sealed_space({element("r", anchor::root()), repeated_element("node", anchor::keyspace("r")), element(fits, anchor::keyspace("r/node"))});
    std::string        nodes;
    for(std::size_t i = 0; i < 10; ++i)
        nodes += "<node>" + leaf(fits) + "</node>\n";
    check_loaded("<r>\n" + nodes + "</r>", space);
    check_refused("<r>\n" + nodes + "<node>" + leaf(fits) + "</node></r>", "line 12, column 7", space);
}

TEST_CASE("a character counts once, however many bytes it has", "[xml][path_length]")
{
    std::string letters;
    for(std::size_t i = 0; i < longest - 2; ++i)
        letters += "\xC3\xA9";
    check_loaded("<r>" + leaf(letters) + "</r>");
    check_refused("<r>" + leaf(letters + "\xC3\xA9") + "</r>", "line 1, column 4");
}

TEST_CASE("the key of an instance counts, in its own path and in the paths below it", "[xml][path_length]")
{
    const std::string  fits  = name_behind("cluster/server//name", longest);
    const config_space space = keyed_space();
    check_loaded("<cluster><server name=\"" + fits + "\"/></cluster>", space);
    check_refused("<cluster><server name=\"" + fits + "a\"/></cluster>", "line 1, column 10", space);
    check_loaded("<cluster><server>" + ("<name>" + fits) + "</name></server></cluster>", space);
    check_refused("<cluster><server>" + ("<name>" + fits) + "a</name></server></cluster>", "line 1, column 18", space);

    const std::string shorter = name_behind("cluster/server//hosts", longest);
    check_loaded("<cluster><server name=\"" + shorter + "\">\n" + leaf("hosts") + "</server></cluster>", space);
    check_refused("<cluster><server name=\"" + shorter + "a\">\n" + leaf("hosts") + "</server></cluster>", "line 2, column 1", space);
}

TEST_CASE("an attribute that gives no value does not count", "[xml][path_length]")
{
    check_loaded("<" + name_behind("", longest) + " inherit=\"none\"/>");
    check_loaded("<cluster><server name=\"" + name_behind("cluster/server//name", longest) + "\" extend=\"wide\"/></cluster>", keyed_space());
}

TEST_CASE("the name of the root does not count when the space gives it", "[xml][path_length]")
{
    const std::string root(longest + 1, 'r');
    const std::string fits = name_behind("", longest);
    CHECK(pulled_in_named_space(root, leaf(fits)) == "loaded");
    CHECK(pulled_in_named_space(root, leaf(fits + "a")) == too_long + "line 2, column 1");
}

TEST_CASE("nested names add up, and the first element beyond the cap is refused", "[xml][path_length]")
{
    // The path of the 40th level has 40 * 101 - 1 = 4039 characters. A start tag has 102.
    const std::string name(100, 'a');
    std::string       text = "1";
    for(std::size_t level = 0; level < 50; ++level)
        text = "<" + name + ">" + text + "</" + name + ">";
    check_refused(text, "line 1, column 4081");
}
