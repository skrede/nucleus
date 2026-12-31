#include "diagnostics/message_row.h"

#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/tokenizer/tokenizer.h"
#include "nucleus/tokenizer/named_args.h"
#include "nucleus/tokenizer/resolver_scope.h"
#include "nucleus/tokenizer/token_resolution.h"
#include "nucleus/tokenizer/tokenizer_builder.h"
#include "nucleus/tokenizer/tokenizer_registry.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <string_view>

using namespace nucleus;
using namespace nucleus::known_failing;
using namespace nucleus::message_test;

namespace {

token_result own_token(std::string_view name)
{
    return "${loop." + std::string(name) + "}";
}

std::string refusal(const std::string &value, std::vector<arg_spec> params = {})
{
    tokenizer_builder loop("loop");
    loop.set_wildcard(own_token);
    tokenizer_builder host("host");
    host.add_function("join", std::move(params), [](const named_args &) -> token_result
                      { return std::string("joined"); });
    const std::vector<tokenizer> installed{std::move(loop).build(), std::move(host).build()};
    config_space_builder         builder;
    for(const tokenizer &each : installed)
        REQUIRE(builder.install_tokenizer(each));
    const load_result result = load_values(builder_result_test::built(builder), {{"a", value}});
    return result ? "" : result.error().message;
}

std::string refusal_in_file(const std::string &value)
{
    const token_result result = resolve_tokens(value, tokenizer_registry{}, "conf/app.conf");
    return result ? "" : result.error().message;
}

std::string unbound_argument(const std::string &text)
{
    const tokenizer_registry none;
    resolver_scope           scope(none);
    const auto               frame  = scope.push_param_frame({});
    const token_result       result = scope.resolve_all("${args." + text + "}");
    return result ? "" : result.error().message;
}

std::string unbound_name_of_frame(const std::string &text)
{
    const tokenizer_registry none;
    resolver_scope           scope(none);
    const auto               frame  = scope.push_scope_frame(text, {});
    const token_result       result = scope.resolve_all("${" + text + ".a}");
    return result ? "" : result.error().message;
}

}

TEST_CASE("an unknown name in a token is shown", "[diagnostics]")
{
    check_rows({{"token: an environment variable that is not set", [](const std::string &text)
                 { return refusal("${env." + text + "}"); }, 0, reaching::any_text},
                {"token: an unknown category", [](const std::string &text)
                 { return refusal("${" + text + ".a}"); }, 0, reaching::any_text},
                {"token: an unknown category of a function", [](const std::string &text)
                 { return refusal("${" + text + ".a(b=c)}"); }, 0, reaching::any_text},
                {"token: a name that its frame does not bind", unbound_name_of_frame, 0, reaching::any_text},
                {"token: an argument that its frame does not bind", unbound_argument, 0, reaching::any_text},
                {"token: an unknown field", [](const std::string &text)
                 { return refusal("${string." + text + "}"); }, 0, reaching::any_text},
                {"token: an unknown function", [](const std::string &text)
                 { return refusal("${string." + text + "(value=a)}"); }, 0, reaching::any_text}});
}

TEST_CASE("an unknown key of the file of a token is shown", "[diagnostics]")
{
    check_rows({{"token: an unknown key of the scope", [](const std::string &text)
                 { return refusal("${scope." + text + "}"); }, 0, reaching::any_text},
                {"token: a location outside any file", [](const std::string &text)
                 { return refusal("${file." + text + "}"); }, 0, reaching::any_text},
                {"token: an unknown key of self", [](const std::string &text)
                 { return refusal_in_file("${self." + text + "}"); }, 0, reaching::any_text},
                {"token: an unknown key of dir", [](const std::string &text)
                 { return refusal_in_file("${dir." + text + "}"); }, 0, reaching::any_text},
                {"token: an unknown key of file", [](const std::string &text)
                 { return refusal_in_file("${file." + text + "}"); }, 0, reaching::any_text}});
}

TEST_CASE("an argument that a token gives wrongly is shown", "[diagnostics]")
{
    check_rows({{"token: an unknown argument", [](const std::string &text)
                 { return refusal("${string.upper(" + text + "=a)}"); }, 0, reaching::any_text},
                {"token: an argument suggested for another", [](const std::string &text)
                 { return refusal("${host.join(a=b)}", {arg_spec::scalar(text, arg_type::string)}); }, 0, reaching::any_text},
                {"token: a missing argument", [](const std::string &text)
                 { return refusal("${host.join()}", {arg_spec::scalar(text, arg_type::string)}); }, 0, reaching::any_text},
                {"token: a list for a single value", [](const std::string &text)
                 { return refusal("${host.join(" + text + "=[a])}", {arg_spec::scalar(text, arg_type::string)}); }, 0, reaching::any_text},
                {"token: an argument of the wrong type", [](const std::string &text)
                 { return refusal("${string.substr(value=a, pos='" + text + "')}"); }, 0, reaching::any_text},
                {"token: an argument given twice", [](const std::string &text)
                 { return refusal("${string.upper(" + text + "=a, " + text + "=b)}"); }, 0, reaching::any_text}});
}

TEST_CASE("a fallback without a reference is shown", "[diagnostics]")
{
    check_rows({{"token: a fallback without a reference", [](const std::string &text)
                 { return refusal("${env." + text + " ?? a}"); }, 0, reaching::any_text}});
}

TEST_CASE("a cycle of tokens is shown", "[diagnostics]")
{
    check_rows({{"token: a cycle", [](const std::string &text)
                 { return refusal("${loop." + text + "}"); }, 0, reaching::any_text}});
}
