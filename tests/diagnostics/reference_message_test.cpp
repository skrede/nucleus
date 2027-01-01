#include "diagnostics/message_row.h"

#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/tokenizer/tokenizer.h"
#include "nucleus/tokenizer/resolve_error.h"
#include "nucleus/tokenizer/tree_tokenizer.h"
#include "nucleus/tokenizer/tokenizer_builder.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <string_view>

using namespace nucleus;
using namespace nucleus::known_failing;
using namespace nucleus::message_test;

namespace {

// The tokenizers `host` and `tree` fail with `reason`, whatever field they are asked for.
std::string refusal(const std::string &reason, const std::string &path, const std::string &value, const std::vector<schema_element> &elements = {})
{
    tokenizer_builder host("host");
    host.set_wildcard([reason](std::string_view) -> token_result
                      { return nucleus::unexpected(resolve_error(resolve_errc::type_mismatch, reason)); });
    const auto fail = [reason](const tree_access &) -> token_result
    { return nucleus::unexpected(resolve_error(resolve_errc::type_mismatch, reason)); };
    const tokenizer      installed = std::move(host).build();
    config_space_builder builder;
    for(const schema_element &declared : elements)
        REQUIRE(builder.register_element(declared));
    REQUIRE(builder.install_tokenizer(installed));
    REQUIRE(builder.install_tree_tokenizer(tree_tokenizer("tree", fail)));
    const load_result result = load_values(builder_result_test::built(builder), {{path, value}});
    return result ? "" : result.error().message;
}

std::string instance_refusal(const std::string &reason)
{
    const anchor server = anchor::keyspace("server");
    return refusal(reason, "server/${tree.a}/port", "1", {element("server", anchor::root()), primary_key_element("name", server), element("port", server)});
}

}

TEST_CASE("the fold shows the entry it refuses and the error of its token", "[diagnostics]")
{
    check_rows({{"fold entry: the error of a host tokenizer", [](const std::string &text)
                 { return refusal(text, "other", "${host.a}"); }, 0, reaching::any_text},
                {"fold entry: the key of a token that fails", [](const std::string &text)
                 { return refusal("failed", text, "${host.a}"); }, 0, reaching::any_text},
                {"fold entry: a malformed key path", [](const std::string &text)
                 { return refusal("", text + "//b", "a"); }, 0, reaching::any_text}});
}

TEST_CASE("a reference that fails shows its key and its error", "[diagnostics]")
{
    check_rows({{"reference: the error of a host tokenizer", [](const std::string &text)
                 { return refusal(text, "other", "${tree.a}"); }, 0, reaching::any_text},
                {"reference: the key of a token that fails", [](const std::string &text)
                 { return refusal("failed", text, "${tree.a}"); }, 0, reaching::any_text},
                {"reference: a token in a key", [](const std::string &text)
                 { return refusal("", "other/${tree.a}" + text, "a"); }, 0, reaching::any_text}});
}

TEST_CASE("an instance name that fails shows the error of its token", "[diagnostics]")
{
    check_rows({{"instance name: the error of a host tokenizer", instance_refusal, 0, reaching::any_text}});
}

TEST_CASE("an error of a host tokenizer with several lines is one line", "[diagnostics]")
{
    const std::string reason = "first\nsecond\n  - third";
    for(const std::string value : {"${host.a}", "${tree.a}"})
        CHECK(refusal(reason, "other", value).ends_with(": first\\nsecond\\n  - third"));
}
