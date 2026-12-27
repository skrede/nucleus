#include "fuzz/xml_scan.h"
#include "fuzz/reference_scan.h"
#include "fuzz/scanned_document.h"

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <string_view>

using nucleus::fuzz::path_cap;
using nucleus::fuzz::path_rule;
using nucleus::fuzz::reference_at;
using nucleus::fuzz::shown;
using nucleus::fuzz::xml_scan;
using nucleus::fuzz::xml_scanner;

namespace fault = nucleus::fuzz::fault;

namespace {

using faults = std::set<std::string_view>;

xml_scan scanned(std::string_view document, const path_rule &rule = {false, {}})
{
    return xml_scanner(document, rule).scan();
}

std::string text_of(const std::string &content)
{
    const xml_scan seen = scanned("<a>" + content + "</a>");
    REQUIRE(seen.faults.empty());
    REQUIRE(seen.values.size() == 1);
    return seen.values.front().text;
}

std::string attribute_of(const std::string &content)
{
    const xml_scan seen = scanned("<a b=\"" + content + "\"/>");
    REQUIRE(seen.faults.empty());
    REQUIRE(seen.values.size() == 1);
    return seen.values.front().text;
}

}

TEST_CASE("the scanner gives each attribute and each bare element with its text", "[fuzz]")
{
    for(const std::string_view document : {R"(<a b="1"><c/><d>x</d></a>)", R"(<a b='1'><c></c><d>x</d></a>)", R"(<a b = "1" ><c /><d>x</d ></a >)",
                                           R"(<a b="1"><!-- <e f="2"/> & --><c/><d>x</d></a>)", R"(<a b="1"><c/><d><![CDATA[x]]></d></a>)",
                                           R"(<?xml version="1.0"?><a b="1"><?p <e/> & ?><c/><d>x</d></a>)", R"(<a inherit="none" b="1"><c/><d>x</d></a>)"})
    {
        CAPTURE(document);
        const xml_scan seen = scanned(document);
        CHECK(shown(seen.values) == " a/b='1' a/c='' a/d='x'");
        CHECK(seen.faults.empty());
    }
    CHECK(shown(scanned(R"(<a b='>"'><d><![CDATA[<e/> & x]]></d></a>)").values) == R"( a/b='>"' a/d='<e/> & x')");
    CHECK(shown(scanned("<a><!-- <b/> <!-- c --><d>x</d></a>").values) == " a/d='x'");
    CHECK(shown(scanned(R"(<a b="c><d/></a><a b="/>)").values) == " a/b='c><d/></a><a b='");
}

TEST_CASE("a root that names the space gives no path, and its `inherit` no value", "[fuzz]")
{
    CHECK(shown(scanned("<a/>").values) == " a=''");
    CHECK(scanned("<a/>", {true, {}}).values.empty());
    CHECK(shown(scanned("<a z='1'><b/></a>", {true, {}}).values) == " z='1' b=''");
    CHECK(scanned(R"(<a inherit="none"/>)").values.empty());
    CHECK(shown(scanned(R"(<a><b inherit="none"/></a>)").values) == " a/b/inherit='none'");
}

TEST_CASE("the key of an instance stands in the paths of its fields, before and behind it", "[fuzz]")
{
    const path_rule in_cluster{false, "c/s"};
    CHECK(shown(scanned("<c><s name='k' p='1'/></c>", in_cluster).values) == " c/s/k/name='k' c/s/k/p='1'");
    CHECK(shown(scanned("<c><s><t><u/></t><name>k</name></s></c>", in_cluster).values) == " c/s/k/t/u='' c/s/k/name='k'");
    CHECK(shown(scanned("<c><s extend='wide' name='k'/><s p='2'/><s/></c>", in_cluster).values) == " c/s/k/name='k' c/s/p='2' c/s=''");
    CHECK(shown(scanned("<s name='k' p='1'/>", {false, "s"}).values) == " s/k/name='k' s/k/p='1'");
    CHECK(shown(scanned("<c><t name='k'/></c>", in_cluster).values) == " c/t/name='k'");
}

// https://www.w3.org/TR/xml/#sec-line-ends and https://www.w3.org/TR/xml/#AVNormalize
TEST_CASE("the text of a value follows the rules of XML", "[fuzz]")
{
    CHECK(text_of("x<!-- c --> <!-- d -->y") == "x y");
    CHECK(text_of("x<!-- c --> <![CDATA[y]]><?p ?>\r\n<!-- d -->z") == "x y\nz");
    CHECK(text_of(" \t<!-- c -->x<!-- d --> \n") == "x");
    CHECK(text_of(" x ") == " x ");
    CHECK(text_of("   ").empty());
    CHECK(text_of("&#32;") == " ");
    CHECK(text_of("<![CDATA[ ]]>") == " ");
    CHECK(text_of("<![CDATA[]]> <![CDATA[]]>") == " ");
    CHECK(text_of("x\r\ny\rz\r\r\n") == "x\ny\nz\n\n");
    CHECK(text_of("<![CDATA[x\r\n\r&amp;]]>") == "x\n\n&amp;");
    CHECK(text_of("&#13;&#10;&lt;&amp;lt;&#xF6;&#x20AC;&#x1F600;") == "\r\n<&lt;\xC3\xB6\xE2\x82\xAC\xF0\x9F\x98\x80");
    CHECK(attribute_of("x\ty\nz\r\nw\rv") == "x y z w v");
    CHECK(attribute_of("&#9;&#10;&#13;&quot;&apos;") == "\t\n\r\"'");
    CHECK(attribute_of("  x  ") == "  x  ");
}

TEST_CASE("a reference names a predefined entity or a character that XML allows", "[fuzz]")
{
    for(const std::string_view text : {"&#13;", "&#xA;", "&amp;", "&lt;", "&gt;", "&quot;", "&apos;", "&#x10FFFF;", "&#0000000000065;"})
    {
        CAPTURE(text);
        CHECK(reference_at(text));
        CHECK(scanned("<a>" + std::string(text) + "</a>").faults.empty());
    }
    for(const std::string_view text : {"& b", "&foo ", "&", "&;", "&#;", "&#x;", "&foo;", "&#0;", "&#1;", "&#xD800;", "&#xFFFE;", "&#x110000;", "&#99999999999;", "&#+65;", "&#X41;"})
    {
        CAPTURE(text);
        CHECK_FALSE(reference_at(text));
        CHECK(scanned("<a>" + std::string(text) + "</a>").faults == faults{fault::reference});
        CHECK(scanned("<a b='" + std::string(text) + "'/>").faults == faults{fault::reference});
    }
}

TEST_CASE("the scanner finds character data outside the root and beside other content", "[fuzz]")
{
    for(const std::string_view document : {"<a/>x", "<a/>&#32;", "<a/><![CDATA[]]>", "x<a/>"})
    {
        CAPTURE(document);
        CHECK(scanned(document).faults == faults{fault::text_outside});
    }
    CHECK(scanned(" <a/>\t\r\n<!-- x --><?p x?>").faults.empty());
    for(const std::string_view document : {"<a>x<b/></a>", "<a><b/>&#32;</a>", "<a><b/><![CDATA[]]></a>", "<a b=''>x</a>"})
    {
        CAPTURE(document);
        CHECK(scanned(document).faults == faults{fault::mixed_content});
    }
    CHECK(scanned("<a>x</a>", {true, {}}).faults == faults{fault::mixed_content});
    CHECK(scanned("<a> <b/>\n</a>").faults.empty());
}

TEST_CASE("the scanner reports broken markup and a wrong number of roots", "[fuzz]")
{
    for(const std::string_view document : {"<a>", "<a></b>", "<a></a b>", "<a b/>", "<a b=1/>", "<a b=\"1/>", "<a / >", "<a/><!-- x", "<a><![CDATA[x</a>", "<a><!DOCTYPE a></a>", "<a/><"})
    {
        CAPTURE(document);
        CHECK(scanned(document).faults.contains(fault::markup));
    }
    CHECK(scanned("").faults == faults{fault::no_root});
    CHECK(scanned("</a>").faults == faults{fault::markup, fault::no_root});
    CHECK(scanned("<a/><b/>").faults == faults{fault::second_root});
}

TEST_CASE("the scanner finds a path beyond the cap, in characters and with the key in it", "[fuzz]")
{
    const std::string longest(path_cap, 'p');
    CHECK(scanned("<" + longest + "/>").faults.empty());
    CHECK(scanned("<" + longest + "p/>").faults == faults{fault::long_path});
    CHECK(scanned("<" + longest + "p inherit='none'/>").faults == faults{fault::long_path});
    CHECK(scanned("<a " + longest + "='1'/>").faults == faults{fault::long_path});
    CHECK(scanned("<" + longest + " inherit='none'/>").faults.empty());
    std::string letters;
    for(std::string::size_type i = 0; i < path_cap; ++i)
        letters += "\xC3\xB6";
    CHECK(scanned("<" + letters + "/>").faults.empty());
    CHECK(scanned("<s name='" + longest + "'/>", {false, "s"}).faults == faults{fault::long_path});
}

TEST_CASE("a DOCTYPE is read to its end, and what the reader refuses in it is found outside comments, instructions and literals", "[fuzz]")
{
    for(const std::string_view subset : {"", "<!ENTITY e 'a>b'><!ELEMENT a ANY>", "<!-- <!ATTLIST <![ %d; ' -->", "<?p <!ATTLIST <![ %d; ' ?>", "<!ENTITY e \"<!ATTLIST <![ %d; '\">",
                                         "<!attlist a b CDATA 'd'>", "<! ATTLIST a b CDATA 'd'>", "<!ENTITY % d 'x'>", "% d", "%1;", "<!ENTITY n 'a''><!ATTLIST a b CDATA 'd'><!ENTITY m 'a''>"})
    {
        CAPTURE(subset);
        const xml_scan seen = scanned("<!DOCTYPE a [" + std::string(subset) + "]><a b='1'/>");
        CHECK(seen.faults.empty());
        CHECK(shown(seen.values) == " a/b='1'");
    }
    CHECK(scanned("<!DOCTYPE a [<!ATTLIST a b CDATA 'd'>]><a/>").faults == faults{fault::attribute_list});
    CHECK(scanned("<a/><!DOCTYPE a [<!-- ' --><!ATTLIST a b CDATA 'd'>]>").faults == faults{fault::attribute_list});
    CHECK(scanned("<!DOCTYPE a [<!ENTITY % d 'x'> %d;]><a/>").faults == faults{fault::parameter_reference});
    CHECK(scanned("<!DOCTYPE a SYSTEM a.dtd%\xC3\xA9;><a/>").faults == faults{fault::parameter_reference});
    CHECK(scanned("<!DOCTYPE a [<![IGNORE['x']]>]><a/>").faults == faults{fault::conditional_section});
    CHECK(scanned("<!DOCTYPE a [<?XML?>]><a/>").faults == faults{fault::misplaced_declaration});
    CHECK(scanned("<!DOCTYPE a [").faults == faults{fault::markup, fault::no_root});
}

TEST_CASE("a declaration stands once, in lower case, behind white space at most", "[fuzz]")
{
    for(const std::string_view document : {"<?xml?><a/>", " \n<?xml version='1.0'?><a/>", "<?xmlversion='1.0'?><a/>", "<a/><?xml-x?>", "<a/><?xml\xC3\xA9?>", "<a/><!-- <?xml?> -->",
                                           "<a><![CDATA[<?xml?>]]></a>", "<a b='<?xml?>'/>", "<a/><?p <?xml?>", "<!DOCTYPE a [<!ENTITY e '<?xml?>'>]><a/>"})
    {
        CAPTURE(document);
        CHECK(scanned(document).faults.empty());
    }
    for(const std::string_view document : {"<!-- c --><?xml?><a/>", "<a/><?xml?>", "<a><?xml?></a>", "<?xml?><?xml?><a/>", "<?XML?><a/>", "<?p?><?xMl version='1.0'?><a/>", "<a/><?xml/ ?>"})
    {
        CAPTURE(document);
        CHECK(scanned(document).faults == faults{fault::misplaced_declaration});
    }
}
