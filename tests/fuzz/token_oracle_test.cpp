#include "fuzz/token_case.h"
#include "fuzz/token_scan.h"
#include "fuzz/token_oracle.h"
#include "fuzz/refusal_oracle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <optional>
#include <string_view>

using nucleus::fuzz::both_passes_read_alike;
using nucleus::fuzz::byte_ceiling;
using nucleus::fuzz::differential_violation;
using nucleus::fuzz::first_pass_space;
using nucleus::fuzz::leak_violation;
using nucleus::fuzz::nesting_violation;
using nucleus::fuzz::no_token_is_text;
using nucleus::fuzz::outcome_in;
using nucleus::fuzz::quotes_a_dollar;
using nucleus::fuzz::refusal_violation;
using nucleus::fuzz::scanned_arms;
using nucleus::fuzz::scanned_token;
using nucleus::fuzz::scanned_tokens;
using nucleus::fuzz::shown;
using nucleus::fuzz::size_violation;
using nucleus::fuzz::token_case;
using nucleus::fuzz::token_case_of;
using nucleus::fuzz::token_outcome;
using nucleus::fuzz::token_violation;
using nucleus::fuzz::tree_space;

using namespace std::string_view_literals;

namespace {

token_case plain(std::string_view value, std::string_view referenced = "B")
{
    return token_case{{value, referenced}, false};
}

token_outcome loaded(const std::string &value)
{
    return token_outcome{{{"a/v", value}}, std::nullopt};
}

token_outcome refused(const std::string &reason)
{
    return token_outcome{{}, reason};
}

}

TEST_CASE("the reader of the token oracle respects quotes and nested braces", "[fuzz]")
{
    const std::vector<scanned_token> tokens = scanned_tokens("a${x.'}'}b}${y.${z.\"${\"}}'${w");
    REQUIRE(tokens.size() == 3);
    CHECK(tokens[0].body == "x.'}'");
    CHECK(tokens[1].body == "y.${z.\"${\"}");
    CHECK(tokens[2].body == "w");
    CHECK(tokens[0].closed);
    CHECK(tokens[1].closed);
    CHECK_FALSE(tokens[2].closed);
    CHECK(scanned_tokens("$ { } '${").size() == 1);
    CHECK(scanned_tokens("a}b").empty());
    CHECK(quotes_a_dollar("${abs:a ?? \"${b}\"}"));
    CHECK(quotes_a_dollar("it's ${b}"));
    CHECK_FALSE(quotes_a_dollar("'a' ${b} \"it's\" ${c}"));
}

TEST_CASE("the reader of the token oracle splits arms outside quotes, nested tokens and lists", "[fuzz]")
{
    CHECK(scanned_arms("abs:a ?? 'x ?? y' ?? f(a ?? b)") == std::vector{"abs:a"sv, "'x ?? y'"sv, "f(a ?? b)"sv});
    CHECK(scanned_arms("abs:${a ?? b}??\t(')' ?? ${)} ?? ()) ?? c") == std::vector{"abs:${a ?? b}"sv, "(')' ?? ${)} ?? ())"sv, "c"sv});
    CHECK(scanned_arms("abs:a ?? f(b ?? c") == std::vector{"abs:a"sv, "f(b ?? c"sv});
    CHECK(scanned_arms("abs:a ?? ") == std::vector{"abs:a"sv, ""sv});
}

TEST_CASE("the differential oracle judges only what both passes read alike", "[fuzz]")
{
    for(const std::string_view value : {""sv, "x"sv, "${host.a}"sv, "x${host.a}y${host.b}"sv, "${host.a"sv, "${host.'a}"sv, "${host.'}'}"sv, "${host.a.b}"sv})
    {
        CAPTURE(value);
        CHECK(both_passes_read_alike(plain(value)));
    }
    for(const std::string_view value : {"${host.a ?? b}"sv, "${host.a??b}"sv, "${host.${host.a}}"sv, "${host.a/b}"sv, "${host.a(b=1)}"sv, "${host.a b}"sv, "${host.a\t}"sv,
                                        "${host.a:b}"sv, "${host.}"sv, "${host}"sv, "${abs:a/b}"sv, "${env.a}"sv, "${'a'}"sv, "${host.a}${rel:b}"sv})
    {
        CAPTURE(value);
        CHECK_FALSE(both_passes_read_alike(plain(value)));
    }
    CHECK_FALSE(both_passes_read_alike(plain("${host.a}", "${host.a ?? b}")));
    CHECK_FALSE(both_passes_read_alike(token_case{{"${host.a}"}, true}));
}

TEST_CASE("two passes that disagree are reported", "[fuzz]")
{
    const token_case at = plain("${host.a}");
    CHECK(differential_violation(at, loaded("61"), loaded("6")) == "the two passes disagree: loaded: a/v='61' | loaded: a/v='6'");
    CHECK(differential_violation(at, loaded("61"), refused("a reason")));
    CHECK(differential_violation(at, refused("a reason"), loaded("61")));
    CHECK(differential_violation(at, loaded("61"), loaded("61")) == std::nullopt);
    CHECK(differential_violation(at, refused("a reason"), refused("another")) == std::nullopt);
    CHECK(differential_violation(plain("${host.a ?? b}"), refused("a reason"), loaded("61")) == std::nullopt);
}

TEST_CASE("the leak oracle judges only an input that cannot give a token as text", "[fuzz]")
{
    for(const std::string_view value : {"${abs:a/b}"sv, "${abs:a/n ?? ${abs:a/b}}"sv, "${abs:a/n ?? 'x'}"sv, "${string.concat(values=[${abs:a/b},c])}"sv, "${host.a"sv})
    {
        CAPTURE(value);
        CHECK(no_token_is_text(plain(value)));
    }
    for(const std::string_view value : {"$${host.a}"sv, "{${host.a}"sv, "${abs:a/b}$"sv, "${abs:a/n ?? '${b}'}"sv, "it's ${host.a}"sv})
    {
        CAPTURE(value);
        CHECK_FALSE(no_token_is_text(plain(value)));
    }
    CHECK_FALSE(no_token_is_text(plain("${abs:a/b}", "${host.a}")));
    CHECK_FALSE(no_token_is_text(plain("${abs:a/b}", "{")));
    CHECK_FALSE(no_token_is_text(token_case{{"${host.a}"}, true}));
}

// A function of the first pass reads a token of the second as text, so string.replace can put quotes into one.
TEST_CASE("the leak oracle passes a token that string.replace has quoted", "[fuzz]")
{
    const token_case at = plain("${string.replace(value=${abs:n ?? z${host.a}z},from=z,to='\"')}");
    CHECK(shown(outcome_in(tree_space(), at)) == "loaded: a/b='B' a/v='${host.a}'");
    CHECK_FALSE(no_token_is_text(at));
}

TEST_CASE("a token that survives a load is reported", "[fuzz]")
{
    const token_case at = plain("${abs:a/n ?? ${abs:a/b}}");
    CHECK(leak_violation(at, loaded("x${abs:a/b}")) == "a loaded value holds a token: loaded: a/v='x${abs:a/b}'");
    CHECK(leak_violation(at, loaded("x$")) == std::nullopt);
    CHECK(leak_violation(at, refused("nested token '${abs:a/b}'")) == std::nullopt);
    CHECK(leak_violation(plain("${abs:a/n ?? \"${b}\"}"), loaded("${b}")) == std::nullopt);
}

TEST_CASE("a load that drops a nested token is reported", "[fuzz]")
{
    for(const std::string_view value : {R"(${abs:a/${abs:a/sel} ?? "x"})"sv, "${abs:a/b ?? ${abs:a/sel}}"sv, R"(${abs:a/none ?? pre"${abs:a/b}"})"sv, R"(${abs:a ?? (x ?? "${b}")})"sv})
    {
        CAPTURE(value);
        CHECK(nesting_violation(plain(value), loaded("x")) == "a nested token that has to be refused loads: loaded: a/v='x'");
        CHECK(nesting_violation(plain("x", value), loaded("x")));
        CHECK(nesting_violation(plain(value), refused("a reason")) == std::nullopt);
    }
    for(const std::string_view value : {R"(${abs:a/none ?? "${abs:a/b}"})"sv, "${string.concat(values=[${abs:a/b},c])}"sv, "${host.a ?? ${abs:b}}"sv,
                                        "${host.a}${abs:a/${abs:b}}"sv, "x"sv, "${abs:a/${abs:b}"sv})
    {
        CAPTURE(value);
        CHECK(nesting_violation(plain(value), loaded("x")) == std::nullopt);
    }
}

TEST_CASE("a value above its input and the byte ceiling is reported", "[fuzz]")
{
    const token_case  at = plain("${abs:a/b}", "12345");
    const std::string longest(15 + byte_ceiling, 'x');
    CHECK(size_violation(at, loaded(longest)) == std::nullopt);
    CHECK(size_violation(at, loaded(longest + "x")) == "'a/v' has 4112 bytes from an input of 15 and a ceiling of 4096");
    CHECK(size_violation(at, refused("a reason")) == std::nullopt);
}

TEST_CASE("a refusal without a reason is reported in the token cases too", "[fuzz]")
{
    CHECK(refusal_violation(""));
    CHECK(refusal_violation("reference resolution failed for 'a/v': "));
    CHECK(refusal_violation("reference resolution failed for 'a/v': a reason") == std::nullopt);
}

TEST_CASE("the first byte of a token case chooses what the resolver gives", "[fuzz]")
{
    CHECK(shown(outcome_in(first_pass_space(), token_case_of("0<${host.a}>"))) == "loaded: a/v='<61>'");
    CHECK(shown(outcome_in(tree_space(), token_case_of("0${host.na ?? host.b}"))) == "loaded: a/v='62'");
    CHECK(shown(outcome_in(first_pass_space(), token_case_of("1${host.a}\0${abs:a/sel}\0S"sv))) == "loaded: a/b='S' a/sel='S' a/v='S'");
    CHECK(shown(outcome_in(tree_space(), token_case_of("1${host.a}\0B\0S\0ignored"sv))) == "loaded: a/b='B' a/sel='S' a/v='B'");
}

TEST_CASE("the token oracle passes inputs of every kind", "[fuzz]")
{
    for(const std::string_view input : {""sv, "0"sv, "1"sv, "0\0\0"sv, "0${host.a}"sv, "0${host.n}"sv, "0${host.a"sv, "0${abs:a/b ?? \"x\"}\0B"sv, "1${host.a}\0${host.b}"sv,
                                        "0${string.replace(value=aaa,from=a,to=b)}"sv, "\xff${host.a}"sv})
    {
        CAPTURE(input);
        CHECK(token_violation(input) == std::nullopt);
    }
}
