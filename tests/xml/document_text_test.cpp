#include "nucleus/xml/document_text.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <cstdint>
#include <initializer_list>

using namespace nucleus::xml;

namespace {

constexpr unit_layout latin1{1, false};
constexpr unit_layout utf16_le{2, false};
constexpr unit_layout utf16_be{2, true};
constexpr unit_layout utf32_le{4, false};
constexpr unit_layout utf32_be{4, true};

std::string bytes(std::initializer_list<std::uint8_t> values)
{
    return {values.begin(), values.end()};
}

std::string utf8(std::uint32_t character)
{
    std::string text;
    append_utf8(text, character);
    return text;
}

void check_fault(const std::string &text, std::size_t offset, const std::string &reason)
{
    const auto fault = character_fault(text);
    REQUIRE(fault);
    CHECK(fault->offset == offset);
    CHECK(fault->reason == reason);
}

const std::string undecodable = "the text is not valid in its encoding";

}

// Unicode 15.0, table 3-6 "UTF-8 Bit Distribution".
TEST_CASE("the first and the last character of every length in UTF-8", "[xml]")
{
    REQUIRE(utf8(0x00) == bytes({0x00}));
    REQUIRE(utf8(0x7F) == bytes({0x7F}));
    REQUIRE(utf8(0x80) == bytes({0xC2, 0x80}));
    REQUIRE(utf8(0x7FF) == bytes({0xDF, 0xBF}));
    REQUIRE(utf8(0x800) == bytes({0xE0, 0xA0, 0x80}));
    REQUIRE(utf8(0xD7FF) == bytes({0xED, 0x9F, 0xBF}));
    REQUIRE(utf8(0xE000) == bytes({0xEE, 0x80, 0x80}));
    REQUIRE(utf8(0xFFFF) == bytes({0xEF, 0xBF, 0xBF}));
    REQUIRE(utf8(0x10000) == bytes({0xF0, 0x90, 0x80, 0x80}));
    REQUIRE(utf8(0x10FFFF) == bytes({0xF4, 0x8F, 0xBF, 0xBF}));
}

TEST_CASE("a number that is no character becomes a byte that is no UTF-8", "[xml]")
{
    for(const std::uint32_t number : {0xD800U, 0xDFFFU, 0x110000U, 0xFFFFFFFFU})
        CHECK(utf8(number) == bytes({0xFF}));
}

TEST_CASE("latin1 and UTF-32 convert unit by unit", "[xml]")
{
    REQUIRE(converted_to_utf8(bytes({'a', 0xE9, 0xFF}), latin1) == bytes({'a', 0xC3, 0xA9, 0xC3, 0xBF}));
    REQUIRE(converted_to_utf8(bytes({0x00, 0xF6, 0x01, 0x00}), utf32_le) == bytes({0xF0, 0x9F, 0x98, 0x80}));
    REQUIRE(converted_to_utf8(bytes({0x00, 0x01, 0xF6, 0x00}), utf32_be) == bytes({0xF0, 0x9F, 0x98, 0x80}));
}

// Unicode 15.0, table 3-5 "UTF-16 Bit Distribution".
TEST_CASE("a surrogate pair at the last position converts", "[xml]")
{
    REQUIRE(converted_to_utf8(bytes({'a', 0x00, 0x3D, 0xD8, 0x00, 0xDE}), utf16_le) == bytes({'a', 0xF0, 0x9F, 0x98, 0x80}));
    REQUIRE(converted_to_utf8(bytes({0x00, 'a', 0xD8, 0x3D, 0xDE, 0x00}), utf16_be) == bytes({'a', 0xF0, 0x9F, 0x98, 0x80}));
    REQUIRE(converted_to_utf8(bytes({0xD8, 0x00, 0xDC, 0x00}), utf16_be) == utf8(0x10000));
    REQUIRE(converted_to_utf8(bytes({0xDB, 0xFF, 0xDF, 0xFF}), utf16_be) == utf8(0x10FFFF));
}

TEST_CASE("half a surrogate pair does not take the next unit with it", "[xml]")
{
    REQUIRE(converted_to_utf8(bytes({0xD8, 0x3D, 0x00, 'b'}), utf16_be) == bytes({0xFF, 'b'}));
    REQUIRE(converted_to_utf8(bytes({0xD8, 0x3D, 0xD8, 0x3D, 0xDE, 0x00}), utf16_be) == bytes({0xFF, 0xF0, 0x9F, 0x98, 0x80}));
    REQUIRE(converted_to_utf8(bytes({0xDE, 0x00, 0x00, 'b'}), utf16_be) == bytes({0xFF, 'b'}));
    REQUIRE(converted_to_utf8(bytes({0xD8, 0x3D}), utf16_be) == bytes({0xFF}));
    REQUIRE(converted_to_utf8(bytes({0xD8, 0x3D, 0xDE}), utf16_be) == bytes({0xFF, 0xFF}));
}

TEST_CASE("bytes that do not complete a unit are no character", "[xml]")
{
    REQUIRE(converted_to_utf8(bytes({0x00, 'a', 0x00}), utf16_be) == bytes({'a', 0xFF}));
    REQUIRE(converted_to_utf8(bytes({'a', 0x00, 'b'}), utf16_le) == bytes({'a', 0xFF}));
    for(const std::size_t count : {1U, 2U, 3U})
        CHECK(converted_to_utf8(bytes({'a', 0x00, 0x00, 0x00}) + std::string(count, '\0'), utf32_le) == bytes({'a', 0xFF}));
}

TEST_CASE("a fault is reported at the offset of its first byte", "[xml]")
{
    REQUIRE_FALSE(character_fault(""));
    REQUIRE_FALSE(character_fault("a\t\r\n" + utf8(0x20) + utf8(0xD7FF) + utf8(0xE000) + utf8(0xFFFD) + utf8(0x10FFFF)));
    check_fault(bytes({0xC3, 0xA9, 0x00, 0x01}), 2, "the character U+0000 is not allowed in XML");
    check_fault(utf8(0xE9) + utf8(0x1F), 2, "the character U+001F is not allowed in XML");
    check_fault("ab" + utf8(0xFFFF), 2, "the character U+FFFF is not allowed in XML");
    check_fault("a" + bytes({0xC0, 0x80}), 1, undecodable);
    check_fault("a" + bytes({0xE2, 0x82}), 1, undecodable);
}
