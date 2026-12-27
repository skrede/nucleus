#include "xml/document_checks_support.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace nucleus::document_checks_test;

namespace {

const std::string attribute_list = "<!ATTLIST server host CDATA \"dflt\">";

std::string not_supported(const std::string &place)
{
    return "xml source: failed to parse input: an attribute-list declaration ('<!ATTLIST') is not supported; write each attribute at its element, at " + place;
}

std::string not_expanded(const std::string &place)
{
    return "xml source: failed to parse input: a reference to a parameter entity is not expanded, so its declarations would be lost; write them out in its place, at " + place;
}

std::string not_allowed(const std::string &place)
{
    return "xml source: failed to parse input: a conditional section ('<![') is not allowed in the DOCTYPE of a document; remove it, at " + place;
}

std::string with_subset(const std::string &subset)
{
    return "<!DOCTYPE server [" + subset + "]>";
}

}

// XML 1.0 Fifth Edition, AttlistDecl: https://www.w3.org/TR/xml/#NT-AttlistDecl
TEST_CASE("an attribute-list declaration in a DOCTYPE is refused at its place", "[xml]")
{
    check_refused(with_subset(attribute_list) + "<server/>", not_supported("line 1, column 19"));
    check_refused(with_subset("<!ELEMENT server ANY>" + attribute_list) + server_text, not_supported("line 1, column 40"));
    check_refused(with_subset("\r\n<!ELEMENT server ANY>\r\n  " + attribute_list) + server_text, not_supported("line 3, column 3"));
    check_refused("<!DOCTYPE\n\n server SYSTEM \"s.dtd\" [" + attribute_list + "]>" + server_text, not_supported("line 3, column 25"));
    check_refused("\xEF\xBB\xBF" + with_subset(attribute_list) + server_text, not_supported("line 1, column 19"));
}

TEST_CASE("an attribute-list declaration is found in every DOCTYPE of the document", "[xml]")
{
    check_refused("<!DOCTYPE server>\n" + with_subset(attribute_list) + server_text, not_supported("line 2, column 19"));
    check_refused(server_text + "\n" + with_subset(attribute_list), not_supported("line 2, column 19"));
}

TEST_CASE("the place of an attribute-list declaration is the same in every encoding", "[xml]")
{
    const std::u16string document = u"\uFEFF<!DOCTYPE server [<!--\u00E9\U0001F600--><!ATTLIST server host CDATA \"d\">]><server/>";
    for(const bool big_endian : {false, true})
        check_refused(encoded(document, big_endian), not_supported("line 1, column 28"));
}

TEST_CASE("what hides no attribute-list declaration does not keep one from being found", "[xml]")
{
    check_refused(with_subset("<!-- it's -->" + attribute_list) + server_text, not_supported("line 1, column 32"));
    check_refused(with_subset("<?p it's?>" + attribute_list) + server_text, not_supported("line 1, column 29"));
    check_refused(with_subset("<!-- <!ATTLIST -->" + attribute_list) + server_text, not_supported("line 1, column 37"));
    check_refused(with_subset("<!ENTITY n \"-->'\">" + attribute_list) + server_text, not_supported("line 1, column 37"));
}

TEST_CASE("the text of an attribute-list declaration is no declaration in a comment, a processing instruction or a literal", "[xml]")
{
    check_loaded(with_subset("<!-- " + attribute_list + " -->") + server_text);
    check_loaded(with_subset("<?p " + attribute_list + "?>") + server_text);
    check_loaded(with_subset("<!ENTITY n '" + attribute_list + "'>") + server_text);
    check_loaded(with_subset("<!ENTITY % n '" + attribute_list + "'>") + server_text);
    check_loaded(with_subset("<!ENTITY n \"--><!ATTLIST\">") + server_text);
    check_loaded("<!DOCTYPE server SYSTEM \"<!ATTLIST\">" + server_text);
}

// XML 1.0 Fifth Edition, PEReference: https://www.w3.org/TR/xml/#NT-PEReference
TEST_CASE("a reference to a parameter entity in a DOCTYPE is refused at its place", "[xml]")
{
    check_refused(with_subset("<!ENTITY % d \"<!ATTLIST server host CDATA 'dflt'>\"> %d;") + "<server/>", not_expanded("line 1, column 71"));
    check_refused(with_subset("<!ENTITY % d SYSTEM \"d.ent\">\n%d;") + server_text, not_expanded("line 2, column 1"));
    check_refused(with_subset("%n;") + server_text, not_expanded("line 1, column 19"));
    check_refused(with_subset("<!-- %a; --><?p %b;?>%_c;") + server_text, not_expanded("line 1, column 40"));
    check_refused(with_subset("%\xC3\xA9;") + server_text, not_expanded("line 1, column 19"));
    check_refused(server_text + "\n" + with_subset("%n;"), not_expanded("line 2, column 19"));
}

// XML allows no reference there: https://www.w3.org/TR/xml/#wfc-PEinInternalSubset
TEST_CASE("a reference to a parameter entity inside a declaration is refused too", "[xml]")
{
    check_refused(with_subset("<!ELEMENT server %content;>") + server_text, not_expanded("line 1, column 36"));
}

TEST_CASE("of an attribute-list declaration and a reference to a parameter entity the first is reported", "[xml]")
{
    check_refused(with_subset(attribute_list + "%n;") + server_text, not_supported("line 1, column 19"));
    check_refused(with_subset("%n;" + attribute_list) + server_text, not_expanded("line 1, column 19"));
}

// XML allows one in an external subset alone: https://www.w3.org/TR/xml/#NT-conditionalSect
TEST_CASE("a conditional section in a DOCTYPE is refused at its place", "[xml]")
{
    check_refused(with_subset("<![IGNORE[\"]]>" + attribute_list + "<!--\"-->") + "<server/>", not_allowed("line 1, column 19"));
    check_refused(with_subset("<![IGNORE[\"]]>%d;<!--\"-->") + server_text, not_allowed("line 1, column 19"));
    check_refused(with_subset("<!ELEMENT server ANY>\n <![INCLUDE[ ]]>") + server_text, not_allowed("line 2, column 2"));
    check_refused(with_subset("<!-- <![ --><?p <![?><!ENTITY n '<!['><![CDATA[a]]>") + server_text, not_allowed("line 1, column 57"));
    check_refused("<!DOCTYPE server <![IGNORE[ ]]>>" + server_text, not_allowed("line 1, column 18"));
    check_refused(server_text + "\n" + with_subset("<![INCLUDE[ ]]>"), not_allowed("line 2, column 19"));
    check_refused(with_subset("<![INCLUDE[" + attribute_list + "]]>") + server_text, not_allowed("line 1, column 19"));
    check_refused(with_subset(attribute_list + "<![INCLUDE[ ]]>") + server_text, not_supported("line 1, column 19"));
}

TEST_CASE("text that only looks like a conditional section loads", "[xml]")
{
    for(const std::string subset : {"<!-- <![IGNORE[\" ]]> -->", "<?p <![INCLUDE[ ]]>?>", "<!ENTITY n '<![IGNORE[ ]]>'>", "<!ENTITY n \"<![\">", "<! [IGNORE[ ]]>"})
        check_loaded(with_subset(subset) + server_text);
    check_loaded("<!DOCTYPE server SYSTEM '<!['>" + server_text);
    check_loaded(with_subset("") + server_with("<![CDATA[<![IGNORE[]]>"), "<![IGNORE[");
}

TEST_CASE("a percent sign that refers to no parameter entity loads", "[xml]")
{
    for(const std::string subset : {"<!ENTITY % d \"<!ELEMENT server ANY>\">", "<!ENTITY\n%\td SYSTEM 'd.ent'>", "<!-- %d; -->", "<?p %d;?>", "<!ENTITY n \"%d;\">", "<!ENTITY % d '%e;'>", "%", "% d;"})
        check_loaded(with_subset(subset) + server_text);
    check_loaded("<!DOCTYPE server SYSTEM \"a%20b.dtd\">" + server_text);
    check_loaded("<!DOCTYPE server PUBLIC \"%p;\" '%b.dtd'>" + server_text);
    check_loaded("<server><host>%d;</host></server>", "%d;");
}

TEST_CASE("a DOCTYPE without an attribute-list declaration loads", "[xml]")
{
    for(const std::string subset : {"", " ", "<!ELEMENT server ANY>", "<!ENTITY n \"b\">", "<!NOTATION n SYSTEM \"n\">", "<!attlist server host CDATA \"d\">"})
        check_loaded(with_subset(subset) + server_text);
    for(const std::string doctype : {"<!DOCTYPE>", "<!DOCTYPE server>", "<!DOCTYPE server PUBLIC \"p\" 's'>", "<!DOCTYPE server><!DOCTYPE server>"})
        check_loaded(doctype + server_text + doctype);
}

TEST_CASE("a reference in a literal of a DOCTYPE is not judged", "[xml]")
{
    check_loaded(with_subset("<!ENTITY n \"&#0;\">") + server_text);
    check_loaded(with_subset("<!ENTITY n \"a & b\">") + server_text);
}

TEST_CASE("a document without a root element is reported as such whatever its DOCTYPE holds", "[xml]")
{
    check_refused(with_subset(attribute_list), "xml source: document has no root element");
}
