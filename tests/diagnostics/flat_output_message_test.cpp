#include "diagnostics/message_row.h"

#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"

#include "nucleus/env/env_emitter.h"

#include "nucleus/argv/argv_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/cli_flag.h"

#include "nucleus/keyspace/key_path.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <utility>

using namespace nucleus;
using namespace nucleus::message_test;

namespace {

config holding(const std::string &key, const std::string &value = "a")
{
    auto made = config::from_values({{key, value}});
    REQUIRE(made);
    return std::move(made).value();
}

std::string refusal(const expected<std::string, error> &rendered)
{
    return rendered ? "" : rendered.error().message;
}

std::string template_refusal(const key_path &anchored_at, const std::string &space_name)
{
    return refusal(argv::render_template(known_failing::sealed_space({element("server", anchor::root())}), {}, anchored_at, space_name));
}

// Behind a piece that ends in a dash, the delimiter of two dashes is found one dash too early.
std::string misread_refusal(const std::string &key, const std::string &space_name)
{
    return refusal(argv::render_document(holding(key), cli_delimiter::parse("--").value(), {}, space_name));
}

}

TEST_CASE("a key that no flag can name is shown", "[diagnostics][argv]")
{
    check_rows({{"argv output: a segment of digits only", [](const std::string &text)
                 { return refusal(argv::render_document(holding(text + "/1"))); }, 0, reaching::one_line_text},
                {"argv output: an ordinal inside the anchor", [](const std::string &text)
                 { return refusal(argv::render_document(holding(text + "/node[0]/box/a"), {}, key_path({text, "node", "box"}))); }, 0, reaching::one_line_text},
                {"argv output: a delimiter inside a segment", [](const std::string &text)
                 { return refusal(argv::render_document(holding(text + "-a"))); }, 0, reaching::one_line_text},
                {"argv output: a key that does not read back", [](const std::string &text)
                 { return misread_refusal(text + "-/a", ""); }, 0, reaching::one_line_text}});
}

TEST_CASE("a space name that no flag can lead with is shown", "[diagnostics][argv]")
{
    check_rows({{"argv output: a space name with the delimiter", [](const std::string &text)
                 { return template_refusal({}, text + "-a"); }, 0, reaching::any_text},
                {"argv output: a space name that does not read back", [](const std::string &text)
                 { return misread_refusal("a/b", text + "-"); }, 0, reaching::one_line_text}});
}

TEST_CASE("an anchor that names no container is shown", "[diagnostics][argv]")
{
    check_rows({{"argv output: an anchor with a misplaced ordinal", [](const std::string &text)
                 { return template_refusal(key_path({text + "[0]"}), ""); }, 0, reaching::any_text},
                {"flat output: an anchor on a scalar", [](const std::string &text)
                 { return refusal(argv::render_document(holding(text), {}, key_path({text}))); }, 0, reaching::one_line_text}});
}

TEST_CASE("a key or a value that no flat record holds is shown", "[diagnostics][argv][env]")
{
    check_rows({{"flat output: a space name with an equals sign", [](const std::string &text)
                 { return refusal(argv::render_document(holding("a"), {}, {}, text + "=")); }, 0, reaching::any_text},
                {"flat output: a value with a line break", [](const std::string &text)
                 { return refusal(env::render_document(holding(text, "a\nb"))); }, 0, reaching::one_line_text},
                {"flat output: a key with the opening of a token", [](const std::string &text)
                 { return refusal(env::render_document(holding(text + "${"))); }, 0, reaching::one_line_text},
                {"flat output: a value with the opening of a token", [](const std::string &text)
                 { return refusal(env::render_document(holding(text, "${"))); }, 0, reaching::one_line_text}});
}
