#include "xml/document_checks_support.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus::document_checks_test;

namespace {

const std::string byte_order_mark = "\xEF\xBB\xBF";

// U+4E00 in GBK, which is the letter U+04BB in UTF-8.
const std::string one_in_gbk = "\xD2\xBB";

const std::string e_acute_in_utf8   = "\xC3\xA9";
const std::string e_acute_in_latin1 = "\xE9";

std::string not_readable(const std::string &encoding, const std::string &place)
{
    return "xml source: failed to parse input: a byte above 0x7F cannot be read in the declared encoding '" + encoding + "'; save the document as UTF-8, at " + place;
}

}

TEST_CASE("a byte above 0x7F is refused in a declared encoding that the reader does not know", "[xml]")
{
    for(const std::string encoding : {"GBK", "gbk", "windows-1252", "Shift_JIS", "US-ASCII", "UTF-16", "UTF-32", "UTF-8 ", ""})
    {
        const std::string document = declared(encoding, server_with("a" + one_in_gbk));
        check_refused(document, not_readable(encoding, "line 2, column 16"));
        check_refused(byte_order_mark + document, not_readable(encoding, "line 2, column 16"));
    }
}

TEST_CASE("a byte above 0x7F counts wherever it stands in the document", "[xml]")
{
    check_refused(declared("GBK", "<!-- " + one_in_gbk + " -->" + server_text), not_readable("GBK", "line 2, column 6"));
    check_refused(declared("GBK", server_text + "\n<!--" + one_in_gbk + "-->"), not_readable("GBK", "line 3, column 5"));
}

TEST_CASE("a document of ASCII alone loads whatever encoding it declares", "[xml]")
{
    for(const std::string encoding : {"GBK", "windows-1252", "Shift_JIS", "US-ASCII", "UTF-16", "UTF-32", ""})
    {
        check_loaded(declared(encoding, server_text));
        check_loaded(byte_order_mark + declared(encoding, server_text));
        check_loaded(declared(encoding, server_with("&#x4E00;")), "\xE4\xB8\x80");
    }
}

TEST_CASE("the known names of an encoding are read in any case", "[xml]")
{
    check_loaded(server_with(e_acute_in_utf8), e_acute_in_utf8);
    for(const std::string encoding : {"utf-8", "UTF-8", "utf8", "UTF8"})
        check_loaded(declared(encoding, server_with(e_acute_in_utf8)), e_acute_in_utf8);
    for(const std::string encoding : {"ISO-8859-1", "iso-8859-1", "latin1", "LATIN1"})
    {
        check_loaded(declared(encoding, server_with(e_acute_in_latin1)), e_acute_in_utf8);
        check_loaded(byte_order_mark + declared(encoding, server_with(e_acute_in_utf8)), e_acute_in_utf8);
    }
}

// XML 1.0 Fifth Edition, XMLDecl: https://www.w3.org/TR/xml/#NT-XMLDecl
TEST_CASE("the declared encoding is found in every spelling of the declaration", "[xml]")
{
    const std::string document = "?>\n" + server_with(one_in_gbk);
    for(const std::string start : {"<?xml version='1.0' encoding='GBK'", "<?xml version=\"1.0\" encoding = \"GBK\" standalone=\"yes\"",
                                   "<?xml\tversion=\"1.0\"\tencoding\t=\t'GBK' ", "<?xml encoding=\"GBK\"", "<?xml version=\"1.0\"encoding=\"GBK\"",
                                   "<?xml version=\"1.0\" encoding=GBK", "<?xml version=\"encoding='UTF-8'\" encoding=\"GBK\""})
        check_refused(start + document, not_readable("GBK", "line 2, column 15"));
    check_loaded("<?xml version='1.0' encoding = 'latin1' standalone='yes'?>" + server_with(e_acute_in_latin1), e_acute_in_utf8);
}

TEST_CASE("what only looks like a declared encoding declares none", "[xml]")
{
    const std::string declaration = "<?xml version=\"1.0\" encoding=\"GBK\"?>";
    const std::string document    = server_with(e_acute_in_utf8);
    for(const std::string start : {"<?xml version=\"encoding='GBK'\"?>", "<?xml version=\"encoding='latin1'\"?>", "<?xml version=\"1.0\" my-encoding=\"GBK\"?>",
                                   "<?xml version=\"1.0\"?><!-- encoding=\"GBK\" -->", "<?xml-stylesheet encoding=\"GBK\"?>"})
        check_loaded(start + document, e_acute_in_utf8);
    check_loaded("<!-- c -->" + declaration + document, e_acute_in_utf8);
    check_loaded(document + declaration, e_acute_in_utf8);
}

TEST_CASE("the encoding that a document in UTF-16 or UTF-32 declares is not judged", "[xml]")
{
    for(const bool big_endian : {false, true})
    {
        check_loaded(encoded(std::u16string(u"\uFEFF<?xml version=\"1.0\" encoding=\"GBK\"?><server><host>\u4E00</host></server>"), big_endian), "\xE4\xB8\x80");
        check_loaded(encoded(std::u32string(U"\uFEFF<?xml version=\"1.0\" encoding=\"GBK\"?><server><host>\u4E00</host></server>"), big_endian), "\xE4\xB8\x80");
    }
}

TEST_CASE("a declaration behind white space alone counts", "[xml]")
{
    check_refused("\n<?xml version=\"1.0\" encoding=\"GBK\"?>" + server_with(one_in_gbk), not_readable("GBK", "line 2, column 51"));
    check_refused(byte_order_mark + " " + declared("GBK", server_with(one_in_gbk)), not_readable("GBK", "line 2, column 15"));
    check_loaded(" " + declared("latin1", server_with(e_acute_in_latin1)), e_acute_in_utf8);
    check_loaded(" " + declared("latin1", server_with(e_acute_in_utf8)), "\xC3\x83\xC2\xA9");
}

TEST_CASE("the name of an unknown encoding is escaped in the refusal", "[xml]")
{
    check_refused(declared("G\x1B[31m\nK", server_with(one_in_gbk)), not_readable("G\\x1b[31m\\nK", "line 3, column 15"));
}
