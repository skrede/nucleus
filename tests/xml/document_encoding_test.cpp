#include "xml/document_checks_support.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus::document_checks_test;
using namespace std::string_literals;

namespace {

const std::string undecodable = "xml source: failed to parse input: the text is not valid in its encoding, at ";

std::string not_allowed(const std::string &character, const std::string &place)
{
    return "xml source: failed to parse input: the character " + character + " is not allowed in XML, at " + place;
}

std::string utf8(const std::u8string &text)
{
    return {text.begin(), text.end()};
}

std::string utf16_host(const std::u16string &host, bool big_endian = false)
{
    return encoded(u"\uFEFF<server><host>" + host + u"</host></server>", big_endian);
}

// The one text in UTF-8, UTF-16 and UTF-32, the last two in both byte orders.
std::vector<std::string> every_encoding(const std::u8string &narrow, const std::u16string &wide, const std::u32string &widest)
{
    return {utf8(narrow), encoded(wide, false), encoded(wide, true), encoded(widest, false), encoded(widest, true)};
}

}

TEST_CASE("a NUL character is refused wherever it stands", "[xml]")
{
    check_refused(server_text + "\0"s, not_allowed("U+0000", "line 1, column 32"));
    check_refused(server_text + "\0"s + server_text, not_allowed("U+0000", "line 1, column 32"));
    check_refused(server_with("a\0b"s), not_allowed("U+0000", "line 1, column 16"));
    check_refused(encoded(u"\uFEFF<server><host>a</host></server>\0"s, false), not_allowed("U+0000", "line 1, column 32"));
    for(const bool big_endian : {false, true})
        check_refused(utf16_host(u"a\0b"s, big_endian), not_allowed("U+0000", "line 1, column 16"));
}

// XML 1.0 Fifth Edition, Char: https://www.w3.org/TR/xml/#NT-Char
TEST_CASE("a character that XML does not allow is refused", "[xml]")
{
    check_refused(server_with("a" + byte(0x01)), not_allowed("U+0001", "line 1, column 16"));
    check_refused(server_with(utf8(u8"\uFFFE")), not_allowed("U+FFFE", "line 1, column 15"));
    check_refused("<!--" + byte(0x1F) + "-->" + server_text, not_allowed("U+001F", "line 1, column 5"));
    check_refused("<server host=\"" + byte(0x0B) + "\"/>", not_allowed("U+000B", "line 1, column 15"));
}

TEST_CASE("a tab, a line feed and a carriage return load", "[xml]")
{
    check_loaded(server_with("a\tb\nc\rd"), "a\tb\nc\nd");
    check_loaded(server_with(utf8(u8"\uFFFD\U0010FFFF")), utf8(u8"\uFFFD\U0010FFFF"));
}

// Unicode 15.0, table 3-7 "Well-Formed UTF-8 Byte Sequences".
TEST_CASE("bytes that are no UTF-8 are refused", "[xml]")
{
    const std::string overlong  = byte(0xC0) + byte(0x80);
    const std::string surrogate = byte(0xED) + byte(0xA0) + byte(0x80);
    const std::string cut_off   = byte(0xE2) + byte(0x82);
    check_refused(server_with("a" + byte(0xFF)), undecodable + "line 1, column 16");
    check_refused(server_with(overlong), undecodable + "line 1, column 15");
    check_refused(server_with(surrogate), undecodable + "line 1, column 15");
    check_refused(server_with(cut_off), undecodable + "line 1, column 15");
    check_refused(server_text + "\n" + cut_off, undecodable + "line 2, column 1");
}

TEST_CASE("an accented letter loads from latin1 and is refused from windows-1252", "[xml]")
{
    const std::string document = server_with(byte(0xE9));
    check_loaded(declared("ISO-8859-1", document), utf8(u8"\u00E9"));
    check_refused(declared("windows-1252", document),
                  "a byte above 0x7F cannot be read in the declared encoding 'windows-1252'; save the document as UTF-8, at line 2, column 15");
    check_refused(document, undecodable + "line 1, column 15");
}

TEST_CASE("a value is the same from UTF-8, UTF-16 and UTF-32", "[xml]")
{
    for(const std::string &text : every_encoding(u8"\uFEFF<server><host>\u00E9\U0001F600</host></server>",
                                                 u"\uFEFF<server><host>\u00E9\U0001F600</host></server>",
                                                 U"\uFEFF<server><host>\u00E9\U0001F600</host></server>"))
        check_loaded(text, utf8(u8"\u00E9\U0001F600"));
}

TEST_CASE("half a surrogate pair and an odd byte are refused in UTF-16", "[xml]")
{
    for(const bool big_endian : {false, true})
    {
        check_refused(utf16_host(u"a\xD800" + u"b"s, big_endian), undecodable + "line 1, column 16");
        check_refused(utf16_host(u"a\xDC00" + u"b"s, big_endian), undecodable + "line 1, column 16");
        check_refused(utf16_host(u"\xDC00\xD800", big_endian), undecodable + "line 1, column 15");
        check_refused(utf16_host(u"a", big_endian) + "x", undecodable + "line 1, column 32");
        check_refused(utf16_host(u"a", big_endian) + "\0"s, undecodable + "line 1, column 32");
    }
}

TEST_CASE("a fault has the same place in every encoding", "[xml]")
{
    for(const std::string &text : every_encoding(u8"\uFEFF<server>\r\n<host>\u00E9\U0001F600\x01</host></server>",
                                                 u"\uFEFF<server>\r\n<host>\u00E9\U0001F600\x01</host></server>",
                                                 U"\uFEFF<server>\r\n<host>\u00E9\U0001F600\x01</host></server>"))
        check_refused(text, not_allowed("U+0001", "line 2, column 9"));
    for(const std::string &text : every_encoding(u8"\uFEFF<server/>\n<!--\u00E9\U0001F600--><b/>",
                                                 u"\uFEFF<server/>\n<!--\u00E9\U0001F600--><b/>",
                                                 U"\uFEFF<server/>\n<!--\u00E9\U0001F600--><b/>"))
        check_refused(text, "more than one root element ('server' at line 1, column 1 and 'b' at line 2, column 10)");
}

TEST_CASE("the encoding that a document in UTF-16 or UTF-32 declares is not judged", "[xml]")
{
    for(const bool big_endian : {false, true})
    {
        check_loaded(encoded(std::u16string(u"\uFEFF<?xml version=\"1.0\" encoding=\"GBK\"?><server><host>\u4E00</host></server>"), big_endian), "\xE4\xB8\x80");
        check_loaded(encoded(std::u32string(U"\uFEFF<?xml version=\"1.0\" encoding=\"GBK\"?><server><host>\u4E00</host></server>"), big_endian), "\xE4\xB8\x80");
        check_loaded(encoded(std::u16string(u"\uFEFF<?xml/ Encoding=\"GBK\"?><server><host>\u4E00</host></server>"), big_endian), "\xE4\xB8\x80");
        check_loaded(encoded(std::u32string(U"\uFEFF<?xml/ Encoding=\"GBK\"?><server><host>\u4E00</host></server>"), big_endian), "\xE4\xB8\x80");
    }
}
