#include "xml/document_checks_support.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus::document_checks_test;

namespace {

const std::string byte_order_mark = "\xEF\xBB\xBF";

std::string at(const std::string &reason, const std::string &place)
{
    return "xml source: failed to parse input: " + reason + ", at " + place;
}

std::string dashes(const std::string &place)
{
    return at("'--' is not allowed inside a comment; end the comment before it with '-->', or write its text without '--'", place);
}

std::string no_space(const std::string &place)
{
    return at("white space or '?>' has to follow the name of a processing instruction; one that ends in '>' reaches to the next '?>'", place);
}

std::string no_name(const std::string &place)
{
    return at("a processing instruction starts with '<?' and its name", place);
}

std::string bracket(const std::string &place)
{
    return at("'<' and '>' are not allowed inside an XML declaration, which ends in '?>'", place);
}

std::string raw_less_than(const std::string &place)
{
    return at("'<' is not allowed in the value of an attribute; write it as '&lt;', or close the quotation mark before it", place);
}

}

// XML 1.0 Fifth Edition, Comment: https://www.w3.org/TR/xml/#NT-Comment
TEST_CASE("two hyphens inside a comment are refused at their place", "[xml]")
{
    check_refused("<server><!-- old -><host>a</host><!-- x --><port>1</port></server>", dashes("line 1, column 36"));
    check_refused("<server><!-- a -- b --><host>a</host></server>", dashes("line 1, column 16"));
    check_refused("<!-- a --->" + server_text, dashes("line 1, column 8"));
    check_refused("<!------ a ------>" + server_text, dashes("line 1, column 5"));
    check_refused(server_text + "\n<!-- a\n -- b -->", dashes("line 3, column 2"));
    check_refused("<!DOCTYPE server [\n<!-- a -- b -->]>" + server_text, dashes("line 2, column 8"));
    check_refused(byte_order_mark + "<!-- a -- b -->" + server_text, dashes("line 1, column 8"));
    for(const bool big_endian : {false, true})
        check_refused(encoded(std::u16string(u"\uFEFF<!--\u00E9\U0001F600--x--><server/>"), big_endian), dashes("line 1, column 7"));
}

TEST_CASE("a comment that XML allows loads", "[xml]")
{
    for(const std::string comment : {"<!---->", "<!-- -->", "<!-- a - b -->", "<!--- a -->", "<!--> a -->", "<!---> a -->", "<!-- it's <host>b</host> -> > -->"})
    {
        check_loaded(comment + server_text + comment);
        check_loaded("<!DOCTYPE server [" + comment + "]>" + server_with("a" + comment));
    }
    check_loaded(server_with("<![CDATA[<!-- a -- b -->]]>"), "<!-- a -- b -->");
    check_loaded(server_with("a -- b"), "a -- b");
    check_loaded("<?p <!-- a -- b -->?>" + server_text);
}

// XML 1.0 Fifth Edition, PI: https://www.w3.org/TR/xml/#NT-PI
TEST_CASE("a processing instruction without white space behind its name is refused", "[xml]")
{
    check_refused("<server><?note><host>a</host><?q?><port>1</port></server>", no_space("line 1, column 15"));
    check_refused("<?p& x?>" + server_text, no_space("line 1, column 4"));
    check_refused("<?x/ml version=\"1.0\"?>" + server_text, no_space("line 1, column 4"));
    check_refused(server_text + "\n<?p?x?>", no_space("line 2, column 4"));
    check_refused("<!DOCTYPE server [<?-- a --><!ATTLIST server host CDATA 'd'><?q?>]><server/>", no_name("line 1, column 21"));
    check_refused("<!DOCTYPE server [<? p?>]>" + server_text, no_name("line 1, column 21"));
    check_refused("<!DOCTYPE server [<?p><!ATTLIST server host CDATA 'd'><?q?>]><server/>", no_space("line 1, column 22"));
}

TEST_CASE("an encoding behind a name that only starts like that of a declaration is not lost", "[xml]")
{
    check_refused("<?xmlversion=\"1.0\" encoding=\"GBK\"?>" + server_with("\xD2\xBB"), no_space("line 1, column 13"));
    check_refused("<?xml-version=\"1.0\" encoding=\"GBK\"?>" + server_text, no_space("line 1, column 14"));
}

TEST_CASE("the text of a processing instruction may hold '>'", "[xml]")
{
    for(const std::string instruction : {"<?p?>", "<?p ?>", "<?p\n>?>", "<?p a > b ?>", "<?p x><host>b</host><?q?>", "<?p ? > ?>"})
        check_loaded(instruction + server_with("a" + instruction));
}

// XML 1.0 Fifth Edition, XMLDecl: https://www.w3.org/TR/xml/#NT-XMLDecl
TEST_CASE("a declaration that ends in '>' is refused where it holds one", "[xml]")
{
    check_refused("<?xml version=\"1.0\"><server><host>a</host></server><?p?><server><port>1</port></server>", bracket("line 1, column 20"));
    check_refused("<?xml version=\"1.0\"\n<server/><?p?>" + server_text, bracket("line 2, column 1"));
    check_refused(byte_order_mark + " <?xml version=\"1.0\"><!DOCTYPE server [<!ATTLIST server host CDATA 'd'>]><?p?><server/>", bracket("line 1, column 21"));
    for(const bool big_endian : {false, true})
        check_refused(encoded(std::u16string(u"\uFEFF<?xml version=\"1.0\"><server/><?p?><server/>"), big_endian), bracket("line 1, column 20"));
}

// XML 1.0 Fifth Edition, AttValue: https://www.w3.org/TR/xml/#NT-AttValue
TEST_CASE("a raw '<' in the value of an attribute is refused at its place", "[xml]")
{
    check_refused("<server host=\"a><port>1</port></server><server host=\"/>", raw_less_than("line 1, column 17"));
    check_refused("<server host=\"a<b\"/>", raw_less_than("line 1, column 16"));
    check_refused("<server\n host='\r\n&amp;<'/>", raw_less_than("line 3, column 6"));
    for(const bool big_endian : {false, true})
        check_refused(encoded(std::u16string(u"\uFEFF<server host='\u00E9<'/>"), big_endian), raw_less_than("line 1, column 16"));
}

TEST_CASE("a '<' written as a reference and a raw '>' load in the value of an attribute", "[xml]")
{
    check_loaded("<server host=\"a&lt;b\"/>", "a<b");
    check_loaded("<server host=\"a&#60;b>c\"/>", "a<b>c");
}
