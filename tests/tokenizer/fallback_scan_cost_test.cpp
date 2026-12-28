#include "tokenizer/counted_text.h"

#include "nucleus/tokenizer/fallback_arms.h"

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

// Doubling the units doubles linear work and quadruples quadratic work.
constexpr double linear_growth_limit    = 2.5;
constexpr double quadratic_growth_floor = 3.0;

constexpr std::array<std::size_t, 3> unit_counts{500, 1000, 2000};

using read_counts = std::array<std::uint64_t, unit_counts.size()>;

struct body_shape
{
    std::string_view head;
    std::string_view unit;
};

constexpr std::array<body_shape, 3> shapes{{
        {"string.upper", "()"},
        {"abs:a/none", " ?? abs:q"},
        {"abs:a/none", " ?? emit.a.b"},
}};

std::string body_of(const body_shape &shape, std::size_t units)
{
    std::string body(shape.head);
    for(std::size_t i = 0; i != units; ++i)
        body += shape.unit;
    return body;
}

template<typename text_type, typename scan_type>
std::vector<std::size_t> operators_in(text_type body, scan_type scan)
{
    std::vector<std::size_t> found;
    for(std::size_t at = scan(body, 0); at != std::string_view::npos; at = scan(body, at + 2))
        found.push_back(at);
    return found;
}

constexpr auto current_scan = [](auto body, std::size_t from)
{ return find_fallback_operator(body, from); };
constexpr auto previous_scan = [](auto body, std::size_t from)
{ return previous_operator_scan(body, from); };

template<typename work_type>
read_counts reads_per_size(const body_shape &shape, work_type work)
{
    read_counts reads{};
    for(std::size_t i = 0; i != unit_counts.size(); ++i)
    {
        std::string const body = body_of(shape, unit_counts[i]);
        work(counted_text(body, reads[i]));
    }
    return reads;
}

double growth(const read_counts &reads, std::size_t step)
{
    return static_cast<double>(reads[step]) / static_cast<double>(reads[step - 1]);
}

std::string random_body(std::mt19937_64 &random)
{
    constexpr std::array<std::string_view, 10> pieces{"'", "\"", "(", ")", "${", "}", "??", "a", "b", " "};
    std::string                                body;
    for(std::uint64_t left = random() % 24; left != 0; --left)
        body += pieces[random() % pieces.size()];
    return body;
}

}

TEST_CASE("splitting a token body into its arms costs linear work", "[token][cost]")
{
    for(const body_shape &shape : shapes)
    {
        read_counts const current  = reads_per_size(shape, [](counted_text body)
                                                    { split_fallback_arms(body); });
        read_counts const previous = reads_per_size(shape, [](counted_text body)
                                                    { operators_in(body, previous_scan); });
        CAPTURE(shape.head, shape.unit, current, previous);
        for(std::size_t step = 1; step != unit_counts.size(); ++step)
        {
            CHECK(growth(current, step) < linear_growth_limit);
            CHECK(growth(previous, step) > quadratic_growth_floor);
        }
    }
}

TEST_CASE("one pass finds the operators that a scan restarted at every list finds", "[token]")
{
    constexpr std::uint64_t  seed = 5489;
    std::mt19937_64          random(seed);
    std::size_t              with_one     = 0;
    std::size_t              with_several = 0;
    std::vector<std::string> disagreeing;
    for(std::size_t i = 0; i != 200000; ++i)
    {
        std::string const              body     = random_body(random);
        std::vector<std::size_t> const expected = operators_in(std::string_view(body), previous_scan);
        if(operators_in(std::string_view(body), current_scan) != expected)
            disagreeing.push_back(body);
        if(!expected.empty())
            ++with_one;
        if(expected.size() > 1)
            ++with_several;
    }
    CAPTURE(seed, disagreeing);
    CHECK(disagreeing.empty());
    CHECK(with_one > 10000);
    CHECK(with_several > 1000);
}
