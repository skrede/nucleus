#include "nucleus/tokenizer/named_args.h"
#include "nucleus/tokenizer/resolve_error.h"
#include "nucleus/tokenizer/builtin_tokenizers.h"
#include "nucleus/tokenizer/builtin_output_size.h"
#include "nucleus/tokenizer/substitution_budget.h"

#include <catch2/catch_test_macros.hpp>

#include <random>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <algorithm>
#include <string_view>

using namespace nucleus;

namespace {

using arguments = std::vector<token_argument>;

token_argument scalar(std::string name, std::string value)
{
    return {std::move(name), false, {std::move(value)}};
}

token_argument list(std::string name, std::vector<std::string> values)
{
    return {std::move(name), true, std::move(values)};
}

std::string random_text(std::mt19937_64 &random, std::uint64_t size_limit)
{
    std::string text;
    for(std::uint64_t left = random() % size_limit; left != 0; --left)
        text += random() % 3 == 0 ? 'b' : 'a';
    return text;
}

// How often the drawn arguments held a case that a wrong rule would measure wrongly.
struct drawn_cases
{
    std::size_t empty_from;
    std::size_t overlapping;
    std::size_t empty_list;
    std::size_t missing_separator;
};

bool holds_overlap(const std::string &text, const std::string &needle)
{
    const std::size_t first = text.find(needle);
    return !needle.empty() && first != std::string::npos && text.find(needle, first + 1) < first + needle.size();
}

arguments replace_arguments(std::mt19937_64 &random, drawn_cases &drawn)
{
    const std::string value = random_text(random, 40);
    const std::string from  = random_text(random, 4);
    if(from.empty())
        ++drawn.empty_from;
    if(holds_overlap(value, from))
        ++drawn.overlapping;
    return {scalar("value", value), scalar("from", from), scalar("to", random_text(random, 12))};
}

arguments concat_arguments(std::mt19937_64 &random, drawn_cases &drawn)
{
    std::vector<std::string> values;
    for(std::uint64_t left = random() % 6; left != 0; --left)
        values.push_back(random_text(random, 8));
    if(values.empty())
        ++drawn.empty_list;
    arguments args{list("values", std::move(values))};
    if(random() % 3 != 0)
        args.push_back(scalar("separator", random_text(random, 6)));
    else
        ++drawn.missing_separator;
    return args;
}

}

TEST_CASE("the size of an output is computed past 32 bits", "[tokenizer][byte-budget]")
{
    const std::string filler(100000, 'a');
    CHECK(builtin_output_size("replace", arguments{scalar("value", filler), scalar("from", "a"), scalar("to", filler)}) == std::uint64_t{10'000'000'000});
    CHECK(builtin_output_size("concat", arguments{list("values", std::vector<std::string>(100001)), scalar("separator", filler)}) == std::uint64_t{10'000'000'000});
}

TEST_CASE("the computed size is the size that the string tokenizer builds", "[tokenizer][byte-budget]")
{
    constexpr std::uint64_t  seed = 5489;
    std::mt19937_64          random(seed);
    drawn_cases              drawn{};
    std::vector<std::string> disagreeing;
    const tokenizer          engine_string = make_string_tokenizer();
    for(std::size_t i = 0; i != 2000; ++i)
    {
        const std::string name = i % 2 == 0 ? "replace" : "concat";
        arguments         args = i % 2 == 0 ? replace_arguments(random, drawn) : concat_arguments(random, drawn);
        std::ranges::rotate(args, args.begin() + static_cast<std::ptrdiff_t>(random() % args.size()));
        const token_result built = engine_string.resolve_function(name, args);
        REQUIRE(built);
        if(builtin_output_size(name, args) != built.value().size())
            disagreeing.push_back(name + " " + std::to_string(i) + ": " + built.value());
    }
    CAPTURE(seed, disagreeing);
    CHECK(disagreeing.empty());
    CHECK(drawn.empty_from > 100);
    CHECK(drawn.overlapping > 100);
    CHECK(drawn.empty_list > 100);
    CHECK(drawn.missing_separator > 100);
}

TEST_CASE("the order of the arguments does not change the size", "[tokenizer][byte-budget]")
{
    CHECK(builtin_output_size("replace", arguments{scalar("value", "aab"), scalar("from", "a"), scalar("to", "xyz")}) == 7);
    CHECK(builtin_output_size("replace", arguments{scalar("to", "xyz"), scalar("from", "a"), scalar("value", "aab")}) == 7);
    CHECK(builtin_output_size("concat", arguments{list("values", {"ab", "", "c"}), scalar("separator", "--")}) == 7);
    CHECK(builtin_output_size("concat", arguments{scalar("separator", "--"), list("values", {"ab", "", "c"})}) == 7);
}

TEST_CASE("a function whose output is no larger than its input has no computed size", "[tokenizer][byte-budget]")
{
    const token_argument value = scalar("value", "text");
    for(const std::string name : {"upper", "lower", "trim", "length", "substr", "unknown"})
    {
        CAPTURE(name);
        CHECK(builtin_output_size(name, arguments{value}) == 0);
        CHECK(builtin_output_size(name, arguments{value, scalar("from", "t"), scalar("to", "xx")}) == 0);
        CHECK(builtin_output_size(name, arguments{list("values", {"a", "b"}), scalar("separator", "--")}) == 0);
    }
}

TEST_CASE("arguments that the call refuses have no computed size", "[tokenizer][byte-budget]")
{
    const token_argument value = scalar("value", "aa");
    const token_argument from  = scalar("from", "a");
    const token_argument to    = scalar("to", "bb");
    const token_argument parts = list("values", {"a", "b"});

    const std::vector<std::pair<std::string, arguments>> refused{
            {"replace", {}},
            {"replace", {from, to}},
            {"replace", {value, to}},
            {"replace", {value, from}},
            {"replace", {list("value", {"aa"}), from, to}},
            {"replace", {value, from, list("to", {"bb"})}},
            {"replace", {value, from, to, scalar("extra", "x")}},
            {"concat", {}},
            {"concat", {scalar("separator", "--")}},
            {"concat", {scalar("values", "ab"), scalar("separator", "--")}},
            {"concat", {parts, list("separator", {"--"})}},
            {"concat", {parts, scalar("extra", "x")}},
    };
    for(const auto &[name, args] : refused)
    {
        CAPTURE(name, args.size());
        CHECK_FALSE(make_string_tokenizer().resolve_function(name, args));
        CHECK(builtin_output_size(name, args) == 0);
    }
}

TEST_CASE("a budget admits what is left of it and counts nothing", "[tokenizer][byte-budget]")
{
    substitution_budget budget(1, 100);
    REQUIRE(budget.charge_bytes(60));
    CHECK(budget.admits(40));
    CHECK(budget.admits(40));
    for(const std::uint64_t size : {std::uint64_t{41}, std::uint64_t{1} << 32})
    {
        CAPTURE(size);
        const expected<void, resolve_error> admitted = budget.admits(size);
        REQUIRE_FALSE(admitted);
        CHECK(admitted.error().code == resolve_errc::budget_exceeded);
        CHECK(admitted.error().message == "expansion byte budget (100) exceeded");
    }
}
