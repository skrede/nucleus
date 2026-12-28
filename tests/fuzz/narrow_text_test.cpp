#include "fuzz/narrow_text.h"
#include "fuzz/reference_scan.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstdint>
#include <optional>
#include <string_view>

using nucleus::fuzz::append_character;
using nucleus::fuzz::character_at;
using nucleus::fuzz::is_wide;
using nucleus::fuzz::narrow_text;
using nucleus::fuzz::utf16_form;

using namespace std::string_view_literals;

namespace {

std::string declared(std::string_view declaration, std::string_view text)
{
    return "<?xml version=\"1.0\" " + std::string(declaration) + "?>" + std::string(text);
}

}

TEST_CASE("a NUL among the first two bytes or a wide byte order mark marks a wider encoding", "[fuzz]")
{
    CHECK(is_wide("<\0a\0"sv));
    CHECK(is_wide("\0<"sv));
    CHECK(is_wide("\xFF\xFE<"));
    CHECK(is_wide("\xFE\xFF"));
    CHECK_FALSE(is_wide("<a/>\0"sv));
    CHECK_FALSE(is_wide("\xEF\xBB\xBF<a/>"));
    CHECK_FALSE(is_wide("h\xC3\xB6st"));
    CHECK_FALSE(is_wide(""));
}

// RFC 3629, sections 3 and 4.
TEST_CASE("only the shortest form of a character is read", "[fuzz]")
{
    for(const std::uint32_t number : {0x0U, 0x7FU, 0x80U, 0x7FFU, 0x800U, 0xD7FFU, 0xE000U, 0xFFFFU, 0x10000U, 0x10FFFFU})
    {
        CAPTURE(number);
        std::string text;
        append_character(text, number);
        const auto read = character_at(text);
        REQUIRE(read);
        CHECK(read->number == number);
        CHECK(read->length == text.size());
        CHECK_FALSE(character_at(text.substr(0, text.size() - 1) + "\xFF"));
    }
    std::string letters;
    for(const std::uint32_t number : {0x24U, 0xA2U, 0x20ACU, 0x1F600U})
        append_character(letters, number);
    CHECK(letters == "\x24\xC2\xA2\xE2\x82\xAC\xF0\x9F\x98\x80");
    for(const std::string_view text : {"\xC0\xAF", "\xC1\xBF", "\xE0\x9F\xBF", "\xF0\x8F\xBF\xBF", "\xED\xA0\x80", "\xED\xBF\xBF", "\xF4\x90\x80\x80", "\xF8\x88\x80\x80\x80", "\x80", "\xC3", "\xC3x", "\xE2\x82"})
    {
        CAPTURE(text);
        CHECK_FALSE(character_at(text));
        CHECK(narrow_text(text) == std::nullopt);
    }
}

TEST_CASE("the declared encoding decides how 8-bit text is read", "[fuzz]")
{
    CHECK(narrow_text("<a>\xC3\xA9</a>") == "<a>\xC3\xA9</a>");
    CHECK(narrow_text("\xEF\xBB\xBF<a>\xC3\xA9</a>") == "<a>\xC3\xA9</a>");
    CHECK(narrow_text("<a>\xE9</a>") == std::nullopt);
    for(const std::string_view name : {"encoding=\"ISO-8859-1\"", "encoding = 'latin1'", "encoding=Latin1", "encoding \"latin1\"", "encoding=\"latin1\"standalone='yes'"})
    {
        CAPTURE(name);
        CHECK(narrow_text(declared(name, "\xE9\x80")) == declared(name, "\xC3\xA9\xC2\x80"));
        CHECK(narrow_text(" \n" + declared(name, "\xE9")) == " \n" + declared(name, "\xC3\xA9"));
    }
    for(const std::string_view name : {"encoding=\"UTF-8\"", "encoding='utf8'"})
    {
        CAPTURE(name);
        CHECK(narrow_text(declared(name, "\xC3\xA9")) == declared(name, "\xC3\xA9"));
        CHECK(narrow_text(declared(name, "\xE9")) == std::nullopt);
    }
    // A byte order mark outweighs a declared latin1.
    CHECK(narrow_text("\xEF\xBB\xBF" + declared("encoding=\"latin1\"", "\xC3\xA9")) == declared("encoding=\"latin1\"", "\xC3\xA9"));
}

TEST_CASE("an unknown encoding and a malformed declaration are read as ASCII alone", "[fuzz]")
{
    for(const std::string_view rest : {"encoding=\"GBK\"", "encoding='windows-1252'", "encoding=\"US-ASCII\"", "encoding=\"UTF-16\"", "encoding=\"\"", "encoding", "Encoding=\"GBK\"", "my-encoding='UTF-8'", "foo='1'",
                                       "/", "encoding='UTF-8' encoding='UTF-8'", "version='1.0'", "encoding=\"UTF-8", "encoding==\"UTF-8\"", "encoding UTF-8", "\xC3\xA9", "standalone=\"encoding='latin1'\""})
    {
        CAPTURE(rest);
        CHECK(narrow_text(declared(rest, "\xC3\xA9")) == std::nullopt);
        CHECK(narrow_text("\xEF\xBB\xBF \t" + declared(rest, "\xC3\xA9")) == std::nullopt);
    }
    CHECK(narrow_text(declared("encoding=\"GBK\"", "<a/>")) == declared("encoding=\"GBK\"", "<a/>"));
    CHECK(narrow_text(declared("Encoding=\"GBK\"", "<a/>")) == declared("Encoding=\"GBK\"", "<a/>"));
    CHECK(narrow_text("<?xml/ encoding='UTF-8'?>\xC3\xA9") == std::nullopt);
}

TEST_CASE("an instruction that is no declaration at the start declares no encoding", "[fuzz]")
{
    for(const std::string_view start : {"<?xmlversion=\"1.0\" encoding=\"GBK\"?>", "<?xml-x encoding='GBK'?>", "<?XML encoding='GBK'?>", "<!-- c --><?xml encoding='GBK'?>", "<?xml encoding='GBK'", "<?xml?>", "<?xml version='2.0'?>"})
    {
        CAPTURE(start);
        const std::string document = std::string(start) + "\xC3\xA9";
        CHECK(narrow_text(document) == document);
    }
}

// Unicode 15.0, table 3-5 "UTF-16 Bit Distribution".
TEST_CASE("the UTF-16 form writes a character past U+FFFF as a surrogate pair", "[fuzz]")
{
    CHECK(utf16_form("<\xC3\xB6") == "\xFF\xFE<\0\xF6\0"sv);
    CHECK(utf16_form("\xE2\x82\xAC\xF0\x9F\x98\x80") == "\xFF\xFE\xAC\x20\x3D\xD8\x00\xDE"sv);
    CHECK(utf16_form("") == "\xFF\xFE");
}
