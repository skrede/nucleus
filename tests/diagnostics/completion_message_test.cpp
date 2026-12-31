#include "diagnostics/message_row.h"

#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/completion/completion.h"

#include "nucleus/keyspace/key_path.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

using namespace nucleus;
using namespace nucleus::message_test;

namespace {

std::string refusal(const config_space &space, std::string_view program, const key_path &anchored_at, std::string_view space_name)
{
    const auto script = space.generate_completion(shell::bash, program, {}, anchored_at, space_name);
    REQUIRE_FALSE(script);
    REQUIRE(script.error().code == errc::malformed_source);
    return script.error().message;
}

config_space space_with(const std::string &name)
{
    return known_failing::sealed_space({element(name, anchor::root())});
}

std::string anchor_refusal(const std::string &text)
{
    const auto anchored_at = key_path::parse(text + "[0]");
    REQUIRE(anchored_at);
    return refusal(space_with(text), "tool", *anchored_at, "");
}

}

TEST_CASE("a completion request that is refused shows its anchor, program and space", "[diagnostics]")
{
    check_rows({{"completion: an anchor with an ordinal on a plain element", anchor_refusal, 0, reaching::utf8_letters},
                {"completion: a program name", [](const std::string &text)
                 { return refusal(space_with("server"), text, {}, ""); }, 0, reaching::any_text},
                {"completion: a space name", [](const std::string &text)
                 { return refusal(space_with("server"), "tool", {}, text); }, 0, reaching::any_text}});
}
