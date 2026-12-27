#include "xml/document_checks_support.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>

using namespace nucleus::document_checks_test;

namespace {

const std::string declares_n = "<!DOCTYPE server [<!ENTITY n \"b\">]>\n";

std::string refused_at(const std::string &reason, const std::string &place)
{
    return "xml source: failed to parse input: " + reason + "; a literal '&' is written '&amp;', at " + place;
}

std::string unknown_entity(const std::string &reference)
{
    return "the entity '" + reference + "' is not one of the five that XML predefines, and entities that a document declares are not supported";
}

struct loading_text
{
    std::string text;
    std::string value;
};

}

// XML 1.0 Fifth Edition, CharRef and its constraint "Legal Character": https://www.w3.org/TR/xml/#NT-CharRef
TEST_CASE("a reference to a character that XML does not allow is refused", "[xml]")
{
    for(const std::string number : {"0", "x0", "1", "x110000", "xD800", "xDFFF", "xFFFE", "99999999999999999999", "xFFFFFFFFFFFFFFFFFFFF"})
    {
        const std::string reference = "&#" + number + ";";
        check_refused(server_with("a" + reference + "b"), refused_at("'" + reference + "' refers to a character that XML does not allow", "line 1, column 16"));
    }
}

TEST_CASE("a numeric reference without a number is refused", "[xml]")
{
    for(const std::string reference : {"&#;", "&#x;", "&#X41;", "&#x4G;", "&#4A;", "&# 65;", "&#-65;"})
        check_refused(server_with(reference), refused_at("'" + reference + "' is not a character reference", "line 1, column 15"));
}

TEST_CASE("a '&' that starts no reference is refused", "[xml]")
{
    const std::string reason = "a '&' starts no reference";
    check_refused(server_with("a & b"), refused_at(reason, "line 1, column 17"));
    check_refused(server_with("a & b; c"), refused_at(reason, "line 1, column 17"));
    check_refused(server_with("a&b"), refused_at(reason, "line 1, column 16"));
    check_refused(server_with("a&"), refused_at(reason, "line 1, column 16"));
    check_refused(server_with("a&&amp;"), refused_at(reason, "line 1, column 16"));
    for(const std::string text : {"&foo", "&", "&;", "&#65", "&1a;"})
        check_refused(server_with(text), refused_at(reason, "line 1, column 15"));
}

TEST_CASE("a reference to an entity that XML does not predefine is refused, declared or not", "[xml]")
{
    check_refused(server_with("&n;"), refused_at(unknown_entity("&n;"), "line 1, column 15"));
    check_refused(declares_n + server_with("&n;"), refused_at(unknown_entity("&n;"), "line 2, column 15"));
    check_refused(server_with("&AMP;"), refused_at(unknown_entity("&AMP;"), "line 1, column 15"));
    check_loaded(declares_n + server_with("a"));
}

TEST_CASE("the name of an unknown entity is escaped in the refusal", "[xml]")
{
    check_refused(server_with("&\xC3\xA9;"), refused_at(unknown_entity("&\\xc3\\xa9;"), "line 1, column 15"));
}

TEST_CASE("a reference to a character loads as that character", "[xml]")
{
    const std::vector<loading_text> texts{{"&#x41;&#65;", "AA"},
                                          {"&#x4a;&#x4A;&#0065;", "JJA"},
                                          {"&amp;&lt;&gt;&quot;&apos;", "&<>\"'"},
                                          {"&amp;#0;", "&#0;"},
                                          {"&amp;amp;", "&amp;"},
                                          {"a&#13;b", "a\rb"},
                                          {"&#9;&#10;", "\t\n"},
                                          {"&#32;", " "},
                                          {"&#x1F600;", "\xF0\x9F\x98\x80"},
                                          {"&#x10FFFF;", "\xF4\x8F\xBF\xBF"}};
    for(const loading_text &row : texts)
        check_loaded(server_with(row.text), row.value);
}

TEST_CASE("references in a value that a comment splits are decoded in each part", "[xml]")
{
    check_loaded(server_with("a&amp;<!-- & -->&lt;b"), "a&<b");
    check_refused(server_with("a&amp;<!-- & -->&lt;&"), refused_at("a '&' starts no reference", "line 1, column 35"));
}

TEST_CASE("a value of many references loads whole", "[xml]")
{
    std::string           text;
    constexpr std::size_t count = 20000;
    for(std::size_t i = 0; i < count; ++i)
        text += "&amp;";
    check_loaded(server_with(text), std::string(count, '&'));
}

// XML 1.0, End-of-Line Handling: https://www.w3.org/TR/xml/#sec-line-ends
TEST_CASE("the place of a faulty reference is counted in the original text", "[xml]")
{
    check_refused(server_with("x\r\ny\r&bad;"), refused_at(unknown_entity("&bad;"), "line 3, column 1"));
    check_refused(server_with("&amp;\r\n&lt;&amp;\r\n \xC3\xA9&bad;"), refused_at(unknown_entity("&bad;"), "line 3, column 3"));
    check_refused(encoded(std::u16string(u"\uFEFF<server>\r\n<host>\u00E9&bad;</host></server>"), false),
                  refused_at(unknown_entity("&bad;"), "line 2, column 8"));
}

TEST_CASE("the first faulty reference of a document is the one reported", "[xml]")
{
    check_refused("<server><host>&a;</host><host>&b;</host></server>", refused_at(unknown_entity("&a;"), "line 1, column 15"));
}

TEST_CASE("white space alone is kept between two pieces of a value and dropped where there is no other piece", "[xml]")
{
    check_loaded(server_with("   "), "");
    check_loaded(server_with("x<!-- c --> <!-- d -->y"), "x y");
    check_loaded(server_with("x<!-- c -->&#32;<!-- d -->y"), "x y");
    check_loaded(server_with("x<!-- c --><![CDATA[ ]]><!-- d -->y"), "x y");
}

TEST_CASE("departures from XML that lose no value load", "[xml]")
{
    check_loaded("<server host=\"a<b\"/>", "a<b");
    check_loaded(server_with("a]]>b"), "a]]>b");
    check_loaded("<server><!-- a -- b --><host>a</host></server>");
    check_loaded(server_text + "<!DOCTYPE server>");
}
