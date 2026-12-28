#include "xml/document_checks_support.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace nucleus::document_checks_test;

namespace {

const std::string attribute_list = "<!ATTLIST server host CDATA \"dflt\">";

std::string not_known(const std::string &place)
{
    return "xml source: failed to parse input: a declaration in a DOCTYPE starts with '<!ELEMENT', '<!ENTITY' or '<!NOTATION'; correct this one or remove it, at " + place;
}

std::string no_literal(const std::string &place)
{
    return "xml source: failed to parse input: a quotation mark is not allowed here in a DOCTYPE, and it could hide the declarations behind it, at " + place;
}

std::string behind_literal(const std::string &place)
{
    return "xml source: failed to parse input: no text may follow a literal in a DOCTYPE; a quotation mark may be missing before it, at " + place;
}

std::string between(const std::string &place)
{
    return "xml source: failed to parse input: no text is allowed between the declarations of a DOCTYPE; it may be a misspelled reference, whose declarations would be lost, at " + place;
}

std::string not_closed(const std::string &place)
{
    return "xml source: failed to parse input: '<' is not allowed inside a declaration of a DOCTYPE; end the declaration with '>' before it, at " + place;
}

std::string with_subset(const std::string &subset)
{
    return "<!DOCTYPE server [" + subset + "]>";
}

}

// XML 1.0 Fifth Edition, markupdecl: https://www.w3.org/TR/xml/#NT-markupdecl
TEST_CASE("a declaration of another name in a DOCTYPE is refused at its place", "[xml]")
{
    for(const std::string declaration : {"<!attlist server host CDATA \"d\">", "<! ATTLIST server host CDATA \"d\">", "<!ATLIST server host CDATA \"d\">", "<!element server ANY>",
                                         "<!ELEMENTS server ANY>", "<! [IGNORE[ ]]>", "<!>", "<!DOCTYPE server>"})
        check_refused(with_subset("\n " + declaration) + server_text, not_known("line 2, column 2"));
    check_refused(server_text + with_subset("<!attlist server host CDATA 'd'>"), not_known("line 1, column 50"));
}

TEST_CASE("a quotation mark where XML allows no literal is refused at its place", "[xml]")
{
    check_refused(with_subset("<!ENTITY n \"a\"\">" + attribute_list + "<!ENTITY m \"a\"\">") + server_text, no_literal("line 1, column 33"));
    check_refused(with_subset("<!ENTITY n \"a\" \"> %d; <!ENTITY m \"a\" \">") + server_text, no_literal("line 1, column 34"));
    for(const std::string before : {"<!ENTITY n a", "<!ENTITY ", "<!ENTITY n a ", "<!ENTITY n SYSTEM 'a' ", "<!ENTITY n PUBLIC 'a' 'b' ", "<!ENTITY n SYSTEM 'a' NDATA n ",
                                    "<!ENTITY PUBLIC 'a' ", "<!ELEMENT server ANY ", "<!NOTATION n ", "<!NOTATION n SYSTEM", "<!ENTITY n 'a'> ", ""})
        check_refused(with_subset("\n" + before + "'>'>") + server_text, no_literal("line 2, column " + std::to_string(before.size() + 1)));
    check_refused("<!DOCTYPE server \"s.dtd\">" + server_text, no_literal("line 1, column 18"));
    check_refused(with_subset("").substr(0, 19) + " '>' >" + server_text, no_literal("line 1, column 21"));
}

TEST_CASE("text behind a literal is refused, because the literal may have reached too far", "[xml]")
{
    check_refused(with_subset("<!ENTITY n \"a>" + attribute_list.substr(0, 27) + "d><!ENTITY m \"b>") + server_text, behind_literal("line 1, column 74"));
    for(const std::string before : {"<!ENTITY n 'a'", "<!ENTITY n 'a' ", "<!ENTITY n SYSTEM 'a' ", "<!NOTATION n PUBLIC 'a' 'b'\t"})
        check_refused(with_subset("\n" + before + "b>") + server_text, behind_literal("line 2, column " + std::to_string(before.size() + 1)));
    check_refused(with_subset("<!NOTATION n SYSTEM 'a' NDATA b>") + server_text, behind_literal("line 1, column 43"));
    check_refused("<!DOCTYPE server SYSTEM 'a'b>" + server_text, behind_literal("line 1, column 28"));
}

// XML 1.0 Fifth Edition, intSubset: https://www.w3.org/TR/xml/#NT-intSubset
TEST_CASE("text between the declarations of a DOCTYPE is refused, because it may be a misspelled reference", "[xml]")
{
    for(const std::string text : {"% d;", "d;", "&d;", "%1d;", "%-d;", "%;", "%", "x"})
    {
        check_refused(with_subset("<!ENTITY % d \"" + attribute_list.substr(0, 27) + "'a'>\">\n " + text) + "<server/>", between("line 2, column 2"));
        check_refused(with_subset(text + "<!ELEMENT server ANY>") + server_text, between("line 1, column 19"));
    }
    check_refused("<!DOCTYPE server [] x>" + server_text, between("line 1, column 21"));
    check_loaded("<!DOCTYPE server [ \t\r\n<!ELEMENT server ANY>\n<!-- d; --> <?p d;?>\n] >" + server_text);
}

TEST_CASE("markup inside a declaration of a DOCTYPE is refused at its place", "[xml]")
{
    check_refused("<!DOCTYPE server<?p [" + attribute_list + "<?q?>]>" + server_text, not_closed("line 1, column 17"));
    for(const std::string &markup : {"<?p " + attribute_list + "?>", std::string("<!-- c -->"), std::string("<!ENTITY m 'a'>")})
        check_refused(with_subset("<!ELEMENT server ANY\n" + markup + ">") + server_text, not_closed("line 2, column 1"));
}

// XML 1.0 Fifth Edition, PubidChar: https://www.w3.org/TR/xml/#NT-PubidChar
TEST_CASE("a public identifier that holds markup is refused", "[xml]")
{
    check_refused(with_subset("<!ENTITY n PUBLIC \">" + attribute_list + "\" 's'>") + server_text, no_literal("line 1, column 37"));
}

TEST_CASE("a literal where XML allows one loads", "[xml]")
{
    for(const std::string subset : {"<!ENTITY n 'a'>", "<!ENTITY n SYSTEM 'a'>", "<!ENTITY n PUBLIC 'a' 'b'>", "<!ENTITY\tn\r\nSYSTEM\n\"a\"\nNDATA g>", "<!ENTITY % n PUBLIC 'a' \"b\" >",
                                    "<!ENTITY SYSTEM 'a'>", "<!ENTITY PUBLIC SYSTEM 'a'>", "<!NOTATION n PUBLIC 'a'>", "<!NOTATION n PUBLIC 'a' 'b'>", "<!ENTITY n '>'><!ENTITY m \"'\">"})
        check_loaded(with_subset(subset) + server_text);
}
