#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/tokenizer/named_args.h"
#include "nucleus/tokenizer/tokenizer.h"
#include "nucleus/tokenizer/tokenizer_builder.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

std::string replace_token(std::size_t value_size, std::size_t replacement_size)
{
    return "${string.replace(value=" + std::string(value_size, 'a') + ",from=a,to=" + std::string(replacement_size, 'b') + ")}";
}

// Joins empty elements, one more than there are commas.
std::string concat_token(std::size_t commas, std::size_t separator_size)
{
    return "${string.concat(values=[" + std::string(commas, ',') + "],separator=" + std::string(separator_size, 'b') + ")}";
}

config_space engine_space()
{
    return sealed_space({});
}

load_result load_token(const config_space &space, const std::string &token, std::size_t byte_budget)
{
    return load_values(space, {{"a/v", token}}, {.expansion_byte_budget = byte_budget});
}

void check_refused(const load_result &result, std::size_t byte_budget)
{
    INFO(outcome_with_reason(result).substr(0, 200));
    REQUIRE_FALSE(result);
    CHECK(result.error().code == errc::unresolved_token);
    CHECK(result.error().message.find("expansion byte budget (" + std::to_string(byte_budget) + ") exceeded") != std::string::npos);
}

// Returns one character, whatever it is asked to replace.
tokenizer host_string()
{
    tokenizer_builder builder("string");
    builder.add_function("replace",
                         {arg_spec::scalar("value", arg_type::string), arg_spec::scalar("from", arg_type::string), arg_spec::scalar("to", arg_type::string)},
                         [](const named_args &) -> token_result
                         { return std::string("h"); });
    return std::move(builder).build();
}

}

// This program fails every request above 256 MiB, so a function that builds its output first ends the load in an exception.
TEST_CASE("string.replace is refused before it builds more than the ceiling", "[tokenizer][byte-budget]")
{
    check_refused(load_token(engine_space(), replace_token(25000, 25000), 0), 67108864);
}

TEST_CASE("string.concat is refused before it builds more than the ceiling", "[tokenizer][byte-budget]")
{
    check_refused(load_token(engine_space(), concat_token(25000, 25000), 0), 67108864);
}

TEST_CASE("string.replace and string.concat load at the size of their output", "[tokenizer][byte-budget]")
{
    for(const std::string &token : {replace_token(50, 4), concat_token(50, 4)})
    {
        CAPTURE(token);
        CHECK(outcome(load_token(engine_space(), token, 200)) == "loaded a/v=" + std::string(200, 'b'));
        check_refused(load_token(engine_space(), token, 199), 199);
    }
}

TEST_CASE("a string tokenizer of the host is not measured by the rule of the engine", "[tokenizer][byte-budget]")
{
    config_space_builder builder;
    CHECK(builder.tokenizer_count() == 2);
    REQUIRE(builder.install_tokenizer(host_string()));
    CHECK(builder.tokenizer_count() == 3);
    const config_space space = builder_result_test::built(builder);
    CHECK(space.tokenizer_count() == 3);
    CHECK(outcome(load_token(space, replace_token(50, 4), 1)) == "loaded a/v=h");
}
