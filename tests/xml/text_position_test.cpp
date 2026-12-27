#include "nucleus/xml/text_position.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>

using namespace nucleus::xml;

namespace {

std::string place(const std::string &text, std::size_t offset)
{
    return shown_position(position_at(text, offset));
}

}

TEST_CASE("a position counts lines and columns from one", "[xml]")
{
    REQUIRE(place("", 0) == "line 1, column 1");
    REQUIRE(place("ab", 0) == "line 1, column 1");
    REQUIRE(place("ab", 1) == "line 1, column 2");
}

// XML 1.0 Fifth Edition, 2.11 End-of-Line Handling: https://www.w3.org/TR/xml/#sec-line-ends
TEST_CASE("a line ends at a line feed and at a carriage return that no line feed follows", "[xml]")
{
    REQUIRE(place("a\nb", 2) == "line 2, column 1");
    REQUIRE(place("a\rb", 2) == "line 2, column 1");
    REQUIRE(place("a\r\nb", 3) == "line 2, column 1");
    REQUIRE(place("a\r\nb", 2) == "line 1, column 3");
    REQUIRE(place("a\r\r\n\nb", 5) == "line 4, column 1");
    REQUIRE(place("a\r", 2) == "line 2, column 1");
}

TEST_CASE("a column counts characters, not bytes", "[xml]")
{
    REQUIRE(place("\xC3\xA9x", 2) == "line 1, column 2");
    REQUIRE(place("\xE2\x82\xACx", 3) == "line 1, column 2");
    REQUIRE(place("\xF0\x9F\x98\x80x", 4) == "line 1, column 2");
}

TEST_CASE("a byte order mark does not count", "[xml]")
{
    REQUIRE(place("\xEF\xBB\xBFx", 0) == "line 1, column 1");
    REQUIRE(place("\xEF\xBB\xBFx", 3) == "line 1, column 1");
    REQUIRE(place("\xEF\xBB\xBFxy", 4) == "line 1, column 2");
    REQUIRE(place("x\xEF\xBB\xBFy", 4) == "line 1, column 3");
}

TEST_CASE("an offset behind the end gives the end", "[xml]")
{
    REQUIRE(place("ab", 99) == "line 1, column 3");
    REQUIRE(place("ab\n", std::string::npos) == "line 2, column 1");
}
