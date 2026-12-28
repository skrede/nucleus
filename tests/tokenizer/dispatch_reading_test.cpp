#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/tokenizer/tokenizer.h"
#include "nucleus/tokenizer/tree_tokenizer.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

const std::string              failed = "unresolved_token: reference resolution failed for 'a/v': ";
const std::vector<std::string> both_categories{"emit", "a(b"};

struct counted_outcome
{
    std::string  text;
    std::int32_t calls;
};

// The value of a/v, or the error code and message, with a counting tree tokenizer under each category.
counted_outcome outcome_with(const std::vector<std::string> &categories, const std::string &value)
{
    std::int32_t calls = 0;
    auto         field = [&calls](const tree_access &access) -> token_result
    {
        ++calls;
        return "<" + std::string(access.field_name) + ">";
    };
    config_space_builder engine;
    for(const std::string &category : categories)
        REQUIRE(engine.install_tree_tokenizer(tree_tokenizer(category, field)));
    const load_result loaded = load_values(builder_result_test::built(engine), {{"a/v", value}});
    return {loaded ? loaded->get("a/v").value_or("") : outcome_with_reason(loaded), calls};
}

void check_without_calls(const std::vector<std::string> &categories, const std::string &value, const std::string &expected)
{
    INFO("input: " << value);
    const counted_outcome outcome = outcome_with(categories, value);
    CHECK(outcome.text == expected);
    CHECK(outcome.calls == 0);
}

void check_list_refused(const std::vector<std::string> &categories, const std::string &value, const std::string &token)
{
    check_without_calls(categories, value, failed + "tree tokenizer token '" + token + "' takes no argument list");
}

}

TEST_CASE("a dot inside a quoted run of a fallback arm marks no tree tokenizer", "[reference][fallback]")
{
    check_without_calls(both_categories, "${abs:a/none ?? 'a.b'(x)}", "'a.b'(x)");
    check_without_calls(both_categories, "${abs:a/none ?? 'it.s' ok}", "'it.s' ok");
    check_without_calls(both_categories, R"(${abs:a/none ?? "a.b"(x)})", R"("a.b"(x))");
    check_without_calls(both_categories, R"(${abs:a/none ?? "it.s" ok})", R"("it.s" ok)");
}

TEST_CASE("an unquoted dot in a fallback arm marks a tree tokenizer", "[reference][fallback]")
{
    check_without_calls(both_categories, "${abs:a/none ?? v1.2}", failed + "unknown tree tokenizer category 'v1'");
    check_without_calls({"emit"}, "${abs:a/none ?? a(b.c)}", failed + "unknown tree tokenizer category 'a(b'");

    const counted_outcome dispatched = outcome_with(both_categories, "${abs:a/none ?? a(b.c}");
    CHECK(dispatched.text == "<c>");
    CHECK(dispatched.calls == 1);
}

TEST_CASE("an argument list is refused whatever the names of category and field hold", "[reference][fallback]")
{
    check_list_refused(both_categories, "${emit.f(x=1)}", "${emit.f(x=1)}");
    check_list_refused(both_categories, "${emit.f'('x=1)}", "${emit.f'('x=1)}");
    check_list_refused(both_categories, "${a(b.c(x=1)}", "${a(b.c(x=1)}");
    check_list_refused(both_categories, "${abs:a/none ?? a(b.c(x=1)}", "${a(b.c(x=1)}");
}

TEST_CASE("an argument list is refused before the category is looked up", "[reference][fallback]")
{
    check_list_refused({"emit"}, "${abs:a/none ?? a(b.c(x=1)}", "${a(b.c(x=1)}");
}
