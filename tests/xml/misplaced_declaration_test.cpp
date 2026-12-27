#include "xml/document_checks_support.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus::document_checks_test;

namespace {

const std::string byte_order_mark = "\xEF\xBB\xBF";

const std::string e_acute_in_utf8   = "\xC3\xA9";
const std::string e_acute_in_latin1 = "\xE9";

std::string misplaced(const std::string &place)
{
    return "xml source: failed to parse input: an XML declaration may stand only at the start of the document, as '<?xml' in lower case, at " + place;
}

// With an encoding or without one, a declaration has the same place.
void check_each_refused(const std::string &before, const std::string &after, const std::string &place)
{
    for(const std::string declaration : {"<?xml version=\"1.0\"?>", "<?xml version=\"1.0\" encoding=\"GBK\"?>", "<?xml?>", "<?XML version=\"1.0\"?>", "<?xMl\n?>"})
        check_refused(before + declaration + after, misplaced(place));
}

}

// XML 1.0 Fifth Edition, prolog: https://www.w3.org/TR/xml/#NT-prolog
TEST_CASE("a declaration behind something else in the prolog is refused at its place", "[xml]")
{
    check_each_refused("<!-- c -->", server_text, "line 1, column 11");
    check_each_refused("<?p x?>\n", server_text, "line 2, column 1");
    check_each_refused("<?xml-stylesheet href=\"s\"?>", server_text, "line 1, column 28");
    check_each_refused("<!DOCTYPE server>", server_text, "line 1, column 18");
    check_each_refused("<!DOCTYPE server [<!ENTITY n \"]>\">]\n>\n ", server_text, "line 3, column 2");
    check_each_refused("<?xml version=\"1.0\"?>", server_text, "line 1, column 22");
    check_each_refused(" <?xml version=\"1.0\"?>\r\n", server_text, "line 2, column 1");
    check_each_refused(byte_order_mark + "<!---->", server_text, "line 1, column 8");
}

TEST_CASE("a declaration in or behind the root element is refused at its place", "[xml]")
{
    check_each_refused(server_text, "", "line 1, column 32");
    check_each_refused(server_text + "\n<!-- c -->", "\n", "line 2, column 11");
    check_each_refused("<server>", "<host>a</host></server>", "line 1, column 9");
    check_each_refused("<server><host>a", "</host></server>", "line 1, column 16");
    check_each_refused("<server><host>a</host >", "</server>", "line 1, column 24");
    check_each_refused("<server host='>'>", "</server>", "line 1, column 18");
    check_each_refused("<server><host><![CDATA[]]]>", "</host></server>", "line 1, column 28");
}

TEST_CASE("a declaration in or behind the internal subset of a DOCTYPE is refused at its place", "[xml]")
{
    check_each_refused("<!DOCTYPE server [", "]>" + server_text, "line 1, column 19");
    check_each_refused("<!DOCTYPE server [<!-- ' --><!ENTITY n '\"'>", "]>" + server_text, "line 1, column 44");
    check_each_refused("<!DOCTYPE server><!DOCTYPE server [\n", "]>" + server_text, "line 2, column 1");
    check_each_refused("<!DOCTYPE server><!DOCTYPE><!DOCTYPE server []>", server_text, "line 1, column 48");
    check_each_refused(server_text + "<!DOCTYPE server>", "", "line 1, column 49");
}

TEST_CASE("a declaration at the start in capital letters is refused", "[xml]")
{
    for(const std::string declaration : {"<?XML version=\"1.0\"?>", "<?Xml version=\"1.0\" encoding=\"latin1\"?>", "<?xmL?>"})
    {
        check_refused(declaration + server_text, misplaced("line 1, column 1"));
        check_refused(byte_order_mark + declaration + server_text, misplaced("line 1, column 1"));
        check_refused("\n " + declaration + server_text, misplaced("line 2, column 2"));
    }
}

TEST_CASE("the place of a misplaced declaration is the same in every encoding", "[xml]")
{
    const std::string before = "<!-- " + e_acute_in_latin1 + " -->";
    check_refused(declared("latin1", before + "<?xml version=\"1.0\"?>" + server_text), misplaced("line 2, column 11"));
    for(const bool big_endian : {false, true})
    {
        check_refused(encoded(std::u16string(u"\uFEFF<!--\u00E9\U0001F600--><?xml version=\"1.0\"?><server/>"), big_endian), misplaced("line 1, column 10"));
        check_refused(encoded(std::u32string(U"\uFEFF<!--\u00E9\U0001F600--><?xml version=\"1.0\"?><server/>"), big_endian), misplaced("line 1, column 10"));
    }
}

TEST_CASE("a declaration at the start loads", "[xml]")
{
    for(const std::string declaration : {"<?xml version=\"1.0\"?>", "<?xml?>", "<?xml version=\"2.0\"?>", "<?xml foo=\"1\"?>", "<?xml version=\"1.0\"/?>"})
        for(const std::string start : {"", " ", "\r\n\t", "\xEF\xBB\xBF", "\xEF\xBB\xBF\n"})
            check_loaded(start + declaration + server_text);
    check_loaded("<?xml version=1.0 encoding=latin1?>" + server_with(e_acute_in_latin1), e_acute_in_utf8);
    for(const bool big_endian : {false, true})
        check_loaded(encoded(std::u16string(u"\uFEFF<?xml version=\"1.0\" encoding=\"UTF-16\"?><server><host>a</host></server>"), big_endian));
}

TEST_CASE("text that only looks like a declaration loads", "[xml]")
{
    const std::string              declaration = "<?xml version=\"1.0\" encoding=\"GBK\"?>";
    const std::vector<std::string> prologs{"<!-- " + declaration + " -->", "<?p " + declaration, "<?p <?XML?>", "<!DOCTYPE server [<!-- " + declaration + " -->]>",
                                           "<!DOCTYPE server [<?p " + declaration + "]>", "<!DOCTYPE server [<!ENTITY n '" + declaration + "'>]>", "<!DOCTYPE server SYSTEM \"<?xml?>\">"};
    for(const std::string &before : prologs)
    {
        check_loaded(before + server_text);
        check_loaded(server_text + before);
    }
    check_loaded(server_with("<![CDATA[" + declaration + "]]>"), declaration);
    check_loaded("<server host='" + declaration + "'/>", declaration);
    check_loaded("<server host = \"'<?XML?>\"></server >", "'<?XML?>");
    check_loaded(server_with("'\">]]><!-- ' -->a"), "'\">]]>a");
}

TEST_CASE("a processing instruction whose name only starts like a declaration loads", "[xml]")
{
    for(const std::string instruction : {"<?xml-stylesheet href=\"s\"?>", "<?xmlfoo?>", "<?xml:foo?>", "<?XML1 x?>", "<?xml.?>", "<?xml_ ?>", "<?xml\xC3\xA9 x?>", "<?xm l?>", "<?x/ml version=\"1.0\"?>"})
    {
        check_loaded(instruction + server_text + instruction);
        check_loaded(server_with("a" + instruction));
    }
}
