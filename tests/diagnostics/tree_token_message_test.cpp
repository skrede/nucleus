#include "diagnostics/message_row.h"

#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/tokenizer/tokenizer.h"
#include "nucleus/tokenizer/tree_tokenizer.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;
using namespace nucleus::message_test;

namespace {

// Field `a` leads to a control character and back. Every other field leads to itself.
token_result next_in_ring(const tree_access &access)
{
    const std::string field(access.field_name);
    if(field == "a")
        return std::string("${ring.\x1b}");
    return "${ring." + (field == "\x1b" ? std::string("a") : field) + "}";
}

// The control character leads to the text of its escape, which ends the line.
token_result next_in_line(const tree_access &access)
{
    return std::string(access.field_name == "\x1b" ? "${line.\\x1b}" : "end");
}

load_result loaded(const std::string &value)
{
    config_space_builder builder;
    REQUIRE(builder.install_tree_tokenizer(tree_tokenizer("ring", next_in_ring)));
    REQUIRE(builder.install_tree_tokenizer(tree_tokenizer("line", next_in_line)));
    return load_values(builder_result_test::built(builder), {{"a", value}});
}

std::string refusal(const std::string &value)
{
    const load_result result = loaded(value);
    return result ? "" : result.error().message;
}

std::string selected_refusal(std::vector<std::pair<std::string, std::string>> values)
{
    const anchor       server = anchor::keyspace("server");
    const config_space space  = sealed_space({element("server", anchor::root()), primary_key_element("name", server), element("port", server), element("alias", anchor::root())});
    const load_result  result = load_values(space, std::move(values));
    return result ? "" : result.error().message;
}

}

TEST_CASE("a token in a wrong place is shown", "[diagnostics]")
{
    check_rows({{"token: arguments of a tree token", [](const std::string &text)
                 { return refusal("${ring.a(b=" + text + ")}"); }, 0, reaching::any_text},
                {"token: a nested token in a fallback arm", [](const std::string &text)
                 { return refusal("${abs:b ?? ${env." + text + "}}"); }, 0, reaching::any_text},
                {"token: a nested token in a path", [](const std::string &text)
                 { return refusal("${abs:${env." + text + "}}"); }, 0, reaching::any_text},
                {"token: an unknown category in a fallback arm", [](const std::string &text)
                 { return refusal("${abs:b ?? " + text + ".a}"); }, 0, reaching::any_text},
                {"token: a body that is no token", [](const std::string &text)
                 { return refusal("${ring.a." + text + "}"); }, 0, reaching::any_text},
                {"token: a tree field with a separator", [](const std::string &text)
                 { return refusal("${ring.a/" + text + "}"); }, 0, reaching::any_text}});
}

TEST_CASE("a path in a token is shown", "[diagnostics]")
{
    check_rows({{"token: a malformed path", [](const std::string &text)
                 { return refusal("${abs:" + text + "//b}"); }, 0, reaching::any_text},
                {"token: an absent target", [](const std::string &text)
                 { return refusal("${abs:" + text + "}"); }, 0, reaching::any_text},
                {"token: an absent relative target", [](const std::string &text)
                 { return refusal("${rel:" + text + "}"); }, 0, reaching::any_text},
                {"token: a relative path above the root", [](const std::string &text)
                 { return refusal("${rel:../" + text + "}"); }, 0, reaching::any_text}});
}

TEST_CASE("a field of the selected instance is shown", "[diagnostics]")
{
    check_rows({{"token: a field without a selected instance", [](const std::string &text)
                 { return selected_refusal({{"alias", "${server." + text + "}"}}); }, 0, reaching::any_text},
                {"token: a field that the selected instance lacks", [](const std::string &text)
                 { return selected_refusal({{"server/a/name", "a"}, {"server/a/port", "${server." + text + "}"}}); }, 0, reaching::any_text}});
}

TEST_CASE("a cycle of tree tokens is shown as its chain in order", "[diagnostics]")
{
    check_rows({{"token: a cycle of tree tokens", [](const std::string &text)
                 { return refusal("${ring." + text + "}"); }, 0, reaching::any_text}});
    CHECK(refusal("${ring.a}").ends_with("cyclic reference: ring.a -> ring.\\x1b -> ring.a"));
}

TEST_CASE("a control character and the text of its escape are two fields", "[diagnostics]")
{
    const load_result result = loaded("${line.\x1b}");
    REQUIRE(result);
    CHECK(result->get("a") == "end");
}
