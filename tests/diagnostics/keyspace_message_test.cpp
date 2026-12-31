#include "diagnostics/message_row.h"

#include "nucleus/config.h"

#include "nucleus/keyspace/key_path.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace nucleus;
using namespace nucleus::message_test;

namespace {

std::string parse_refusal(const std::string &path)
{
    const auto parsed = key_path::parse(path);
    return parsed ? "" : parsed.error();
}

std::string empty_segment_refusal(const std::string &text)
{
    return parse_refusal(text + "//port");
}

std::string malformed_segment_refusal(const std::string &text)
{
    return parse_refusal("server/" + text + "[x]");
}

std::string mixed_shape_refusal(const std::string &text)
{
    const auto made = config::from_values({{text + "/a", "1"}, {text + "[0]/a", "1"}});
    return made ? "" : made.error().message;
}

}

TEST_CASE("the parser of key paths shows the path it refuses", "[diagnostics]")
{
    check_rows({{"key path: an empty segment", empty_segment_refusal, 0, reaching::any_text},
                {"key path: a malformed indexed segment", malformed_segment_refusal, 0, reaching::any_text}});
}

TEST_CASE("a path that is stored with and without an ordinal is shown", "[diagnostics]")
{
    check_rows({{"storage shape: a leaf with and without an ordinal", mixed_shape_refusal, 0, reaching::one_line_text}});
}
