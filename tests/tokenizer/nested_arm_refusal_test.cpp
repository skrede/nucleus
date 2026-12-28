#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/tokenizer/tokenizer.h"
#include "nucleus/tokenizer/tree_tokenizer.h"
#include "nucleus/tokenizer/tokenizer_builder.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <utility>
#include <string_view>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

constexpr std::string_view failed    = "unresolved_token: reference resolution failed for 'a/v': ";
constexpr std::string_view arm_rule  = " in a fallback arm is not resolved; quote the whole arm to use it as text";
constexpr std::string_view path_rule = " in an abs: or rel: path is not resolved; a path is read as written";

struct refused_value
{
    std::string text;
    std::string nested;
};

struct resolver_calls
{
    std::int32_t host;
    std::int32_t emit;
};

load_result load_counted(const std::string &value, resolver_calls &calls)
{
    auto host = [&calls](std::string_view) -> token_result
    {
        ++calls.host;
        return std::string("HOST");
    };
    auto emit = [&calls](const tree_access &) -> token_result
    {
        ++calls.emit;
        return std::string("EMIT");
    };
    tokenizer_builder wildcard("host");
    wildcard.set_wildcard(host);
    const tokenizer      installed = std::move(wildcard).build();
    config_space_builder engine;
    REQUIRE(engine.install_tokenizer(installed));
    REQUIRE(engine.install_tree_tokenizer(tree_tokenizer("emit", emit)));
    return load_values(builder_result_test::built(engine), {{"a/b", "B"}, {"a/sel", "b"}, {"a/v", value}});
}

// The value of a/v, or the error code and message; no resolver of the host may have run.
std::string outcome_without_calls(const std::string &value)
{
    resolver_calls    calls{0, 0};
    const load_result loaded = load_counted(value, calls);
    INFO("input: " << value);
    CHECK(calls.host == 0);
    CHECK(calls.emit == 0);
    return loaded ? loaded->get("a/v").value_or("") : outcome_with_reason(loaded);
}

void check_refused(const std::vector<refused_value> &values, std::string_view rule)
{
    for(const refused_value &each : values)
    {
        INFO("input: " << each.text);
        CHECK(outcome_without_calls(each.text) == std::string(failed) + "nested token '" + each.nested + "'" + std::string(rule));
    }
}

}

TEST_CASE("a nested token in an unquoted fallback arm is refused by name", "[reference][fallback]")
{
    check_refused({{"${abs:a/none ?? ${abs:a/b}}", "${abs:a/b}"},
                   {"${abs:a/none ?? ${rel:./b}}", "${rel:./b}"},
                   {"${abs:a/none ?? ${env.HOME}}", "${env.HOME}"},
                   {"${abs:a/none ?? ${emit.f}}", "${emit.f}"},
                   {"${abs:a/none ?? ${host.q}}", "${host.q}"},
                   {"${abs:a/none ?? node-${abs:a/b}}", "${abs:a/b}"},
                   {"${abs:a/none ?? emit.f(x=${abs:a/b})}", "${abs:a/b}"},
                   {"${abs:a/none ?? x ?? ${abs:a/b}}", "${abs:a/b}"},
                   {"${abs:a/none ?? abs:a/c ?? ${abs:a/b}}", "${abs:a/b}"}},
                  arm_rule);
}

TEST_CASE("quoting only a part of a fallback arm does not make its nested token text", "[reference][fallback]")
{
    check_refused({{R"(${abs:a/none ?? pre"${abs:a/b}"})", "${abs:a/b}"},
                   {R"(${abs:a/none ?? "${abs:a/b}" "x"})", "${abs:a/b}"},
                   {"${abs:a/none ?? pre'${abs:a'}", "${abs:a'"}},
                  arm_rule);
}

TEST_CASE("a nested token is refused in an arm behind one that has a value", "[reference][fallback]")
{
    check_refused({{"${abs:a/b ?? ${abs:a/b}}", "${abs:a/b}"},
                   {R"(${abs:a/b ?? "x" ?? ${abs:c}})", "${abs:c}"},
                   {"${emit.f ?? ${abs:a/b}}", "${abs:a/b}"}},
                  arm_rule);
}

TEST_CASE("a nested token in a reference path is refused in every arm", "[reference][fallback]")
{
    check_refused({{"${abs:a/${abs:a/sel}}", "${abs:a/sel}"},
                   {R"(${abs:a/${abs:a/sel} ?? "x"})", "${abs:a/sel}"},
                   {R"(${rel:./${host.q} ?? "x"})", "${host.q}"},
                   {R"(${abs:"a/${host.q}" ?? "x"})", "${host.q}"},
                   {"${abs:a/none ?? abs:a/${abs:a/sel}}", "${abs:a/sel}"},
                   {"${abs:a/b ?? rel:./${abs:a/sel}}", "${abs:a/sel}"}},
                  path_rule);
}

TEST_CASE("a fallback arm that is one quoted run keeps a nested token as text", "[reference][fallback]")
{
    CHECK(outcome_without_calls(R"(${abs:a/none ?? "${abs:a/b}"})") == "${abs:a/b}");
    CHECK(outcome_without_calls("${abs:a/none ?? '${abs:a/b}'}") == "${abs:a/b}");
    CHECK(outcome_without_calls(R"(${abs:a/none ?? "x"})") == "x");
}

TEST_CASE("a nested token outside a fallback arm and a path keeps its reading", "[reference][fallback]")
{
    const std::string reason(failed);
    CHECK(outcome_without_calls("${emit.${abs:a/b}}") == reason + "unrecognized token body 'emit.${abs:a/b}'");
    CHECK(outcome_without_calls(R"(${emit.f(x=${abs:a/b}) ?? "x"})") == reason + "tree tokenizer token '${emit.f(x=${abs:a/b})}' takes no argument list");
    CHECK(outcome_without_calls("${string.concat(values=[${abs:a/b},c])}") == "Bc");
}

TEST_CASE("an argument list in a fallback arm that is not reached does not fail the load", "[reference][fallback]")
{
    CHECK(outcome_without_calls("${abs:a/b ?? emit.f(x=1)}") == "B");
}

TEST_CASE("a nested token in an arm fails the load only for the instance that is selected", "[reference][fallback]")
{
    const anchor       below = anchor::keyspace("server");
    const config_space space = sealed_space({element("server", anchor::root()), primary_key_element("name", below), unique_element("user", below)});
    const auto         load  = [&space](const std::string &selected)
    {
        load_options options;
        options.selection = selected;
        return outcome_with_reason(load_values(space, {{"server/a/user", "1"}, {"server/b/user", "${rel:none ?? ${rel:name}}"}}, options));
    };
    CHECK(load("a") == "loaded server/user=1");
    CHECK(load("b") == "unresolved_token: reference resolution failed for 'server/user': nested token '${rel:name}'" + std::string(arm_rule));
}
