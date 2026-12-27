#include "nucleus/xml/sibling_ledger.h"

#include <catch2/catch_test_macros.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>

using nucleus::xml::sibling_ledger;

namespace {

bool always() { return true; }

bool never() { return false; }

}

TEST_CASE("a child given again clashes with the first one unless it repeats", "[xml]")
{
    sibling_ledger given;
    CHECK(given.admit_child("host", 10, never) == std::nullopt);
    CHECK(given.admit_child("port", 20, never) == std::nullopt);
    CHECK(given.admit_child("host", 30, never) == std::optional<std::size_t>(10));
    CHECK(given.admit_child("tag", 40, always) == std::nullopt);
    CHECK(given.admit_child("tag", 50, always) == std::nullopt);
}

TEST_CASE("an attribute clashes with an attribute and with a child, even one that repeats", "[xml]")
{
    sibling_ledger given;
    CHECK(given.admit_attribute("tag", 10) == std::nullopt);
    CHECK(given.admit_attribute("tag", 20) == std::optional<std::size_t>(10));
    CHECK(given.admit_child("tag", 30, always) == std::optional<std::size_t>(10));
}

TEST_CASE("a released attribute leaves its name to a child", "[xml]")
{
    sibling_ledger given;
    CHECK(given.admit_attribute("extend", 10) == std::nullopt);
    given.release("extend");
    given.release("inherit");
    CHECK(given.admit_child("extend", 20, never) == std::nullopt);
    CHECK(given.admit_child("extend", 30, never) == std::optional<std::size_t>(20));
}

TEST_CASE("the ledger asks once whether a name repeats, however often it occurs", "[xml]")
{
    std::uint32_t  asked = 0;
    sibling_ledger given;
    for(std::size_t offset = 0; offset < 10000; ++offset)
        REQUIRE(given.admit_child("tag", offset, [&asked]
                                  { ++asked; return true; }) == std::nullopt);
    CHECK(asked == 1);
}

TEST_CASE("the ledger does not ask about a name that occurs once", "[xml]")
{
    std::uint32_t  asked = 0;
    sibling_ledger given;
    CHECK(given.admit_child("tag", 0, [&asked]
                            { ++asked; return true; }) == std::nullopt);
    CHECK(asked == 0);
}
