#include "nucleus/xml/references.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

using namespace nucleus::xml;

namespace {

const std::string advice = "; a literal '&' is written '&amp;'";

void check_decoded(const std::string &text, const std::string &expected)
{
    CAPTURE(text);
    const auto decoded = decoded_references(text);
    REQUIRE(decoded);
    CHECK(*decoded == expected);
}

void check_fault(const std::string &text, std::size_t offset, const std::string &reason)
{
    CAPTURE(text);
    const auto decoded = decoded_references(text);
    REQUIRE_FALSE(decoded);
    CHECK(decoded.error().offset == offset);
    CHECK(decoded.error().reason == reason + advice);
}

}

TEST_CASE("the number of a reference is read up to the last character and stays above it", "[xml]")
{
    REQUIRE(character_number("1114111", 10) == std::optional<std::uint32_t>(0x10FFFF));
    REQUIRE(character_number("10FFFF", 16) == std::optional<std::uint32_t>(0x10FFFF));
    REQUIRE(character_number("10ffff", 16) == std::optional<std::uint32_t>(0x10FFFF));
    REQUIRE(character_number(std::string(40, '0') + "65", 10) == std::optional<std::uint32_t>(65));
    // 2^32 + 0x41 and 2^32 + 65 are 'A' to arithmetic that wraps.
    for(const std::string &digits : {std::string("110000"), std::string("100000041"), std::string(40, 'F'), std::string(40, '9')})
        CHECK(character_number(digits, 16).value_or(0) > 0x10FFFF);
    for(const std::string &digits : {std::string("1114112"), std::string("4294967361"), std::string(40, '9')})
        CHECK(character_number(digits, 10).value_or(0) > 0x10FFFF);
}

TEST_CASE("what is no number in its base is not read", "[xml]")
{
    for(const std::string_view digits : {"", "4A", "x41", " 65", "65 ", "-1", "+1"})
        CHECK_FALSE(character_number(digits, 10));
    for(const std::string_view digits : {"", "4G", "x41", "4 1"})
        CHECK_FALSE(character_number(digits, 16));
}

TEST_CASE("references decode at the start, at the end and next to each other", "[xml]")
{
    check_decoded("", "");
    check_decoded("no reference;", "no reference;");
    check_decoded("&lt;a", "<a");
    check_decoded("a&gt;", "a>");
    check_decoded("&amp;&amp;", "&&");
    check_decoded("a&#65;&#x42;;b", "aAB;b");
    check_decoded("&amp;lt;", "&lt;");
    check_decoded("&#xE9;&#x20AC;", "\xC3\xA9\xE2\x82\xAC");
}

TEST_CASE("the fault of a reference is reported at its '&'", "[xml]")
{
    check_fault("&", 0, "a '&' starts no reference");
    check_fault("a&", 1, "a '&' starts no reference");
    check_fault("&amp;&x", 5, "a '&' starts no reference");
    check_fault("&lt;b&#0;&#1;", 5, "'&#0;' refers to a character that XML does not allow");
    check_fault("ab&#;", 2, "'&#;' is not a character reference");
    check_fault("\xC3\xA9&#x1b;", 2, "'&#x1b;' refers to a character that XML does not allow");
}

TEST_CASE("a '&' of a value is found in the source behind line ends that the value lost", "[xml]")
{
    const std::string source = "&a>&b\r\n\r\n&c\r\n&d";
    const std::string value  = "&b\n\n&c\n&d";
    REQUIRE(offset_in_source(source, 3, value, 0) == source.find("&b"));
    REQUIRE(offset_in_source(source, 3, value, value.find("&c")) == source.find("&c"));
    REQUIRE(offset_in_source(source, 3, value, value.find("&d")) == source.find("&d"));
}
