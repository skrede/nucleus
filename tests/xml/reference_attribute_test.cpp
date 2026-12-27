#include "xml/document_checks_support.h"

#include "known_failing/load_test_support.h"

#include "known_failing/xml/entry_points.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>

using namespace nucleus;
using namespace nucleus::known_failing;
using namespace nucleus::document_checks_test;

namespace {

const std::string no_reference = "a '&' starts no reference";

std::string refused_at(const std::string &reason, const std::string &place)
{
    return "xml source: failed to parse input: " + reason + "; a literal '&' is written '&amp;', at " + place;
}

std::string unknown_entity(const std::string &reference)
{
    return "the entity '" + reference + "' is not one of the five that XML predefines, and entities that a document declares are not supported";
}

std::string attribute(const std::string &host)
{
    return "<server host=\"" + host + "\"/>";
}

config_space cluster_space()
{
    return sealed_space({element("cluster", anchor::root()), element("host", anchor::keyspace("cluster")), element("server", anchor::keyspace("cluster")),
                         primary_key_element("name", anchor::keyspace("cluster/server")), element("port", anchor::keyspace("cluster/server"))});
}

load_result load_child(const std::string &child)
{
    load_options options;
    options.document_paths = {"child.xml"};
    options.make_document  = [child](const std::string &path)
    {
        const std::string text = path == "child.xml" ? child : path == "base.xml" ? "<server host=\"base\"/>"
                                                                                  : "";
        return source_handle(xml_source::from(xml_source_options::of_string(text)));
    };
    return load_config(server_space(), source_stack{}, options);
}

}

TEST_CASE("a faulty reference in an attribute is refused at its '&'", "[xml]")
{
    for(const std::string reference : {"&#0;", "&#x110000;", "&#xD800;", "&#xFFFE;", "&#99999999999999999999;"})
        check_refused(attribute("a" + reference), refused_at("'" + reference + "' refers to a character that XML does not allow", "line 1, column 16"));
    for(const std::string reference : {"&#;", "&#x;", "&#X41;", "&#x4G;", "&# 65;"})
        check_refused(attribute(reference), refused_at("'" + reference + "' is not a character reference", "line 1, column 15"));
    for(const std::string text : {"a & b", "a & b;", "a &", "a &;", "a &foo"})
        check_refused(attribute(text), refused_at(no_reference, "line 1, column 17"));
    check_refused(attribute("&n;"), refused_at(unknown_entity("&n;"), "line 1, column 15"));
    check_refused("<!DOCTYPE server [<!ENTITY n \"b\">]>\n" + attribute("&n;"), refused_at(unknown_entity("&n;"), "line 2, column 15"));
}

TEST_CASE("a reference to a character in an attribute loads as that character", "[xml]")
{
    check_loaded(attribute("&#x41;&#65;"), "AA");
    check_loaded(attribute("&amp;&lt;&gt;&quot;&apos;"), "&<>\"'");
    check_loaded(attribute("&amp;#0;"), "&#0;");
    check_loaded(attribute("&amp;amp;"), "&amp;");
    check_loaded(attribute("a&#13;b"), "a\rb");
    check_loaded(attribute("&#x1F600;"), "\xF0\x9F\x98\x80");
}

// XML 1.0, Attribute-Value Normalization: https://www.w3.org/TR/xml/#AVNormalize
TEST_CASE("white space from a reference survives in an attribute and written white space becomes a space", "[xml]")
{
    check_loaded(attribute("a&#10;b&#9;c"), "a\nb\tc");
    check_loaded(attribute("a\r\nb\tc"), "a b c");
}

TEST_CASE("the place of a faulty reference in an attribute is counted in the original text", "[xml]")
{
    check_refused("<server\n  host=\"a\r\nb &\"/>", refused_at(no_reference, "line 3, column 3"));
    check_refused("<server\r\n port = '&amp;&amp;'\r\n host\r\n =\r\n '&amp;\r\n\r\n\xC3\xA9 &'/>", refused_at(no_reference, "line 7, column 3"));
    check_refused("<server a=\"1\" host=\"&\"/>", refused_at(no_reference, "line 1, column 21"));
    check_refused("\xEF\xBB\xBF" + attribute("&"), refused_at(no_reference, "line 1, column 15"));
    check_refused(encoded(std::u16string(u"\uFEFF<server>\n<\u00E9 host=\"\u00E9&\"/></server>"), true), refused_at(no_reference, "line 2, column 11"));
}

TEST_CASE("the first faulty reference is the one reported, in an attribute or in text", "[xml]")
{
    check_refused("<server a=\"&a;\" b=\"&b;\">&c;</server>", refused_at(unknown_entity("&a;"), "line 1, column 12"));
    check_refused("<server><host>&c;</host><host a=\"&a;\"/></server>", refused_at(unknown_entity("&c;"), "line 1, column 15"));
}

TEST_CASE("a primary key is read decoded", "[xml]")
{
    const std::string text = "<cluster><server name=\"a&amp;b\"><port>1</port></server><server name=\"c\"><port>2</port></server></cluster>";
    load_options      options;
    options.selection = "a&b";
    CHECK(outcomes(cluster_space(), text, options) == std::vector<std::string>(2, "loaded cluster/server/name=a&b cluster/server/port=1"));
    const std::string message = refused_at("'&#0;' refers to a character that XML does not allow", "line 1, column 24");
    check_refusal(load_document(cluster_space(), "<cluster><server name=\"&#0;\"/></cluster>"), message);
}

TEST_CASE("the path of a parent document is read decoded", "[xml]")
{
    const load_result loaded = load_child("<server inherit=\"&#x62;ase.xml\"/>");
    CAPTURE(outcome_with_reason(loaded));
    CHECK(outcome(loaded) == "loaded server/host=base");
    check_refusal(load_child("<server inherit=\"a & b.xml\"/>"), refused_at(no_reference, "line 1, column 20"));
}

TEST_CASE("a '&' in a CDATA section, a comment and a processing instruction stays as it is", "[xml]")
{
    check_loaded(server_with("<![CDATA[a&#0;&n;&]]>"), "a&#0;&n;&");
    check_loaded("<!-- & &#0; -->" + server_with("<!-- & &#0; -->a<?p &n; ?>") + "<?p & ?>");
}

TEST_CASE("a referenced white space beside an element is mixed content, as a referenced letter is", "[xml]")
{
    const std::string mixed = "element 'cluster' mixes character data with child elements; mixed content is not a supported configuration shape, at line 1, column 1";
    for(const std::string reference : {"&#32;", "&#65;"})
    {
        const std::string text = "<cluster>" + reference + "<host>a</host></cluster>";
        check_refusal(load_document(cluster_space(), text), mixed);
        check_refusal(load_file(cluster_space(), text), mixed);
    }
}

TEST_CASE("a reference beneath more elements than the cap allows does not exhaust the stack", "[xml]")
{
    constexpr std::size_t depth = 200000;
    std::string           text;
    for(std::size_t i = 0; i < depth; ++i)
        text += "<a>";
    text += "&amp;";
    for(std::size_t i = 0; i < depth; ++i)
        text += "</a>";
    const load_result result = load_document(server_space(), text);
    REQUIRE_FALSE(result);
    CHECK(result.error().code == errc::malformed_source);
    CHECK(result.error().message.find("depth cap") != std::string::npos);
}
