#include "diagnostics/message_row.h"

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

}

TEST_CASE("the parser of key paths shows the path it refuses", "[diagnostics]")
{
    check_rows({{"key path: an empty segment", empty_segment_refusal, 0, reaching::any_text},
                {"key path: a malformed indexed segment", malformed_segment_refusal, 0, reaching::any_text}});
}
