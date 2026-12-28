#include "tokenizer/counted_text.h"

#include "nucleus/identity.h"

#include "nucleus/tokenizer/substring_search.h"
#include "nucleus/tokenizer/token_resolution.h"
#include "nucleus/tokenizer/builtin_tokenizers.h"
#include "nucleus/tokenizer/tokenizer_registry.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <random>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <string_view>

using namespace nucleus;
using namespace nucleus::scan_cost_test;

namespace {

// Doubling the text doubles linear work and quadruples quadratic work.
constexpr double linear_growth_limit    = 2.5;
constexpr double quadratic_growth_floor = 3.0;

constexpr std::array<std::size_t, 3> text_sizes{1000, 2000, 4000};

using read_counts = std::array<std::uint64_t, text_sizes.size()>;

template<typename text_type>
std::vector<std::size_t> occurrences(text_type text, text_type needle)
{
    std::vector<std::size_t> found;
    for_each_occurrence(text, needle, [&found](std::size_t at)
                        { found.push_back(at); });
    return found;
}

std::vector<std::size_t> occurrences_by_find(std::string_view text, std::string_view needle)
{
    std::vector<std::size_t> found;
    if(needle.empty())
        return found;
    for(std::size_t at = text.find(needle); at != std::string_view::npos; at = text.find(needle, at + needle.size()))
        found.push_back(at);
    return found;
}

// Compares the needle anew at every position, which is quadratic in the worst case.
std::size_t plain_search(counted_text text, std::string_view needle)
{
    std::size_t at = 0;
    while(at != text.size() && !text.substr(at).starts_with(needle))
        ++at;
    return at;
}

double growth(const read_counts &reads, std::size_t step)
{
    return static_cast<double>(reads[step]) / static_cast<double>(reads[step - 1]);
}

std::string random_text(std::mt19937_64 &random, std::uint64_t size_limit)
{
    std::string text;
    for(std::uint64_t left = random() % size_limit; left != 0; --left)
        text += random() % 2 == 0 ? 'a' : 'b';
    return text;
}

}

TEST_CASE("a search costs linear work where a plain one is quadratic", "[token][cost]")
{
    read_counts linear{};
    read_counts plain{};
    for(std::size_t i = 0; i != text_sizes.size(); ++i)
    {
        const std::string text(text_sizes[i], 'a');
        std::string       needle((text_sizes[i] / 2) - 1, 'a');
        needle += 'b';
        CHECK(occurrences(counted_text(text, linear[i]), counted_text(needle, linear[i])).empty());
        CHECK(plain_search(counted_text(text, plain[i]), needle) == text.size());
    }
    CAPTURE(linear, plain);
    for(std::size_t step = 1; step != text_sizes.size(); ++step)
    {
        CHECK(growth(linear, step) < linear_growth_limit);
        CHECK(growth(plain, step) > quadratic_growth_floor);
    }
}

TEST_CASE("a search finds what the standard one finds behind each match", "[token]")
{
    constexpr std::uint64_t  seed = 5489;
    std::mt19937_64          random(seed);
    std::size_t              with_several = 0;
    std::vector<std::string> disagreeing;
    for(std::size_t i = 0; i != 200000; ++i)
    {
        const std::string              text     = random_text(random, 32);
        const std::string              needle   = random_text(random, 7);
        const std::vector<std::size_t> expected = occurrences_by_find(text, needle);
        if(occurrences(std::string_view(text), std::string_view(needle)) != expected)
            disagreeing.insert(disagreeing.end(), {needle, text});
        if(expected.size() > 1)
            ++with_several;
    }
    CAPTURE(seed, disagreeing);
    CHECK(disagreeing.empty());
    CHECK(with_several > 10000);
}

TEST_CASE("a needle that cannot occur is not read", "[token]")
{
    std::uint64_t reads = 0;
    CHECK(occurrences(counted_text("abc", reads), counted_text("", reads)).empty());
    CHECK(occurrences(counted_text("", reads), counted_text("", reads)).empty());
    CHECK(occurrences(counted_text("abc", reads), counted_text("abca", reads)).empty());
    CHECK(reads == 0);
}

TEST_CASE("string.replace replaces matches from left to right without overlap", "[token][string]")
{
    tokenizer_registry registry;
    registry.add(make_string_tokenizer(), owner_token{});
    CHECK(resolve_tokens("${string.replace(value=aaaa, from=aa, to=b)}", registry).value() == "bb");
    CHECK(resolve_tokens("${string.replace(value=aaaaa, from=aa, to=b)}", registry).value() == "bba");
    CHECK(resolve_tokens("${string.replace(value=aaaa, from='', to=b)}", registry).value() == "aaaa");
    CHECK(resolve_tokens("${string.replace(value=aa, from=aaa, to=b)}", registry).value() == "aa");
}
