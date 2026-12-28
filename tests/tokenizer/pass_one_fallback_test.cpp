#include "support/builder_result_test_support.h"

#include "nucleus/error.h"
#include "nucleus/identity.h"
#include "nucleus/config_space.h"

#include "nucleus/config_source/source_stack.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/tokenizer/tokenizer.h"
#include "nucleus/tokenizer/resolve_error.h"
#include "nucleus/tokenizer/tree_tokenizer.h"
#include "nucleus/tokenizer/token_resolution.h"
#include "nucleus/tokenizer/tokenizer_builder.h"
#include "nucleus/tokenizer/builtin_tokenizers.h"
#include "nucleus/tokenizer/tokenizer_registry.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstdint>
#include <utility>
#include <string_view>

using nucleus::config_space_builder;
using nucleus::load_config;
using nucleus::owner_token;
using nucleus::resolve_errc;
using nucleus::resolve_tokens;
using nucleus::runtime_source;
using nucleus::source_stack;
using nucleus::tokenizer_registry;

namespace {

tokenizer_registry core_registry()
{
    tokenizer_registry r;
    r.add(nucleus::make_env_tokenizer(), owner_token{});
    r.add(nucleus::make_string_tokenizer(), owner_token{});
    return r;
}

std::string operator_refusal(const std::string &token)
{
    return "?? is valid only in a token that starts with abs:, rel: or a tree tokenizer category, not in '" + token + "'";
}

std::string resolved(std::string_view text)
{
    auto r = resolve_tokens(text, core_registry());
    return r ? r.value() : r.error().message;
}

void check_refused(const std::string &text)
{
    INFO("input: " << text);
    auto r = resolve_tokens(text, core_registry());
    REQUIRE_FALSE(r.has_value());
    INFO(nucleus::to_string(r.error().code) << ": " << r.error().message);
    CHECK(r.error().code == resolve_errc::parse_error);
    CHECK(r.error().message == operator_refusal(text));
}

nucleus::load_result load_value(config_space_builder &engine, std::string const &value)
{
    runtime_source src;
    src.set("a/v", value);
    return load_config(nucleus::builder_result_test::built(engine), source_stack{std::move(src)}, {});
}

}

TEST_CASE("a top-level ?? in a token that cannot carry one is a parse error naming the token", "[resolve][fallback]")
{
    check_refused("${env.NUCLEUS_NOPE ?? \"x\"}");
    check_refused("${string.upper(value=a) ?? \"x\"}");
    check_refused("${\"x\" ?? y}");
    check_refused("${ abs:a ?? \"x\"}");
}

TEST_CASE("a ?? beside a nested head is refused before the head is resolved", "[resolve][fallback]")
{
    check_refused("${env.${env.NUCLEUS_NOPE_INNER} ?? x}");
}

TEST_CASE("a ?? inside an argument list, a quoted run or a nested token is not the outer token's operator",
          "[resolve][fallback]")
{
    CHECK(resolved("${string.upper(value=a??b)}") == "A??B");
    CHECK(resolved("${string.upper(value='a??b')}") == "A??B");
    CHECK(resolved("${string.concat(values=[${abs:a ?? \"z\"}])}") == "${abs:a ?? \"z\"}");
    CHECK(resolved("${string.upper(value=a)}??x") == "A??x");
}

TEST_CASE("a load holding a ?? in a token that cannot carry one fails with unresolved_token naming the token", "[resolve][fallback]")
{
    config_space_builder engine;
    auto                 loaded = load_value(engine, "${env.NUCLEUS_NOPE ?? \"x\"}");
    REQUIRE_FALSE(loaded.has_value());
    INFO(loaded.error().message);
    CHECK(loaded.error().code == nucleus::errc::unresolved_token);
    CHECK(loaded.error().message.ends_with(operator_refusal("${env.NUCLEUS_NOPE ?? \"x\"}")));
}

TEST_CASE("a ?? is refused before a wildcard tokenizer that would answer the token is called", "[resolve][fallback]")
{
    std::int32_t calls    = 0;
    auto         any_name = [&calls](std::string_view name) -> nucleus::token_result
    {
        ++calls;
        return std::string(name);
    };

    nucleus::tokenizer_builder host("host");
    host.set_wildcard(any_name);
    const nucleus::tokenizer installed = std::move(host).build();
    config_space_builder     engine;
    REQUIRE(engine.install_tokenizer(installed));
    auto loaded = load_value(engine, R"(${host.NAME ?? "x"})");
    CHECK(calls == 0);
    REQUIRE_FALSE(loaded.has_value());
    INFO(loaded.error().message);
    CHECK(loaded.error().code == nucleus::errc::unresolved_token);
    CHECK(loaded.error().message.ends_with(operator_refusal(R"(${host.NAME ?? "x"})")));
}

TEST_CASE("a tree tokenizer token keeps its ?? for the reference pass", "[resolve][fallback]")
{
    auto emit = [](const nucleus::tree_access &) -> nucleus::token_result
    { return "emitted"; };

    config_space_builder engine;
    REQUIRE(engine.install_tree_tokenizer(nucleus::tree_tokenizer("emit", emit)));
    auto loaded = load_value(engine, "${emit.f ?? \"x\"}");
    REQUIRE(loaded.has_value());
    CHECK(loaded.value().get("a/v").value() == "emitted");
}
