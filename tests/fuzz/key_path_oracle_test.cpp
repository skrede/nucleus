#include "fuzz/field_input.h"
#include "fuzz/key_path_oracle.h"

#include "nucleus/keyspace/key_path.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <optional>
#include <string_view>

using nucleus::key_path;
using nucleus::fuzz::field_input;
using nucleus::fuzz::grammar_admits;
using nucleus::fuzz::key_path_violation;
using nucleus::fuzz::split_fields;

using fields = std::vector<std::string_view>;

TEST_CASE("an empty fuzz input has no options and one empty field", "[fuzz]")
{
    const field_input input = split_fields("");
    REQUIRE(input.options == 0);
    REQUIRE(input.fields == fields{""});
}

TEST_CASE("the first byte of a fuzz input holds the options", "[fuzz]")
{
    REQUIRE(split_fields("\xff").options == 0xff);
    REQUIRE(split_fields("\xff").fields == fields{""});
    REQUIRE(split_fields("1server/port").options == '1');
    REQUIRE(split_fields("1server/port").fields == fields{"server/port"});
}

TEST_CASE("a NUL byte separates the fields of a fuzz input", "[fuzz]")
{
    using namespace std::string_view_literals;
    REQUIRE(split_fields("\0\0"sv).options == 0);
    REQUIRE(split_fields("\0\0"sv).fields == fields{"", ""});
    REQUIRE(split_fields("0server\0\0port\0"sv).fields == fields{"server", "", "port", ""});
}

TEST_CASE("the key path grammar admits non-empty segments with a canonical ordinal", "[fuzz]")
{
    for(const std::string_view text : {"server", "cluster[0]/node[10]/host", "node[4294967295]", "a]", "a]b[1]", "h\xc3\xb6st", "\xff"})
    {
        CAPTURE(text);
        REQUIRE(grammar_admits(text));
        REQUIRE(key_path_violation(text) == std::nullopt);
    }
}

TEST_CASE("the key path grammar refuses empty segments and malformed ordinals", "[fuzz]")
{
    for(const std::string_view text : {"", "/", "/a", "a/", "a//b", "[", "[0]", "a[", "a[]", "a[0", "a[0]b", "a[01]", "a[+1]", "a[1][2]",
                                       "a[4294967296]", "a[10000000000]"})
    {
        CAPTURE(text);
        REQUIRE_FALSE(grammar_admits(text));
        REQUIRE(key_path_violation(text) == std::nullopt);
    }
}

// The field format splits at a NUL byte, so no corpus file can hold this path.
TEST_CASE("a key path keeps a NUL byte inside a segment", "[fuzz]")
{
    const std::string_view text("no\0de[1]/host", 13);
    REQUIRE(key_path::parse(text));
    REQUIRE(key_path_violation(text) == std::nullopt);
}
