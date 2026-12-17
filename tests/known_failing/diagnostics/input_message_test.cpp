#include "known_failing/diagnostics/forged_message.h"

#include "known_failing/load_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/argv/argv_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/utility/escaped_text.h"
#include "nucleus/utility/display_controls.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

config_space server_space()
{
    return sealed_space({element("server", anchor::root()), element("host", anchor::keyspace("server"))});
}

std::string refusal(const std::string &path, const std::string &text)
{
    const load_result result = load_values(server_space(), {{path, text}});
    return result ? "" : result.error().message;
}

std::string argument_refusal(const std::string &position)
{
    return refusal("server/host", "${string.substr(value=a, pos='" + position + "')}");
}

std::string undeclared_refusal(const std::string &segment)
{
    return refusal("server/" + segment, "a");
}

// An opening bracket without an ordinal is no key path.
std::string malformed_refusal(const std::string &segment)
{
    return refusal("server/" + segment + "[", "a");
}

std::string flag_refusal(const std::string &name)
{
    const config_space space = server_space();
    argv_source        flags(std::vector<std::string>{"--server-" + name + "=a"});
    flags.recognize_with(recognizer_of(space));
    const load_result result = load_config(space, source_stack{std::move(flags)});
    return result ? "" : result.error().message;
}

}

TEST_CASE("a tokenizer argument error escapes the value it quotes", "[known_failing][diagnostics][!shouldfail]")
{
    REQUIRE(misquoted_parts(argument_refusal(forging_text), 0, forging_text) == "");
}

TEST_CASE("a key-path error escapes the path it quotes", "[known_failing][diagnostics][!shouldfail]")
{
    const std::vector<std::string> verdicts{misquoted_parts(malformed_refusal(forging_text), 0, forging_text),
                                            misquoted_parts(undeclared_refusal(forging_text), 1, forging_text)};
    REQUIRE(verdicts == std::vector<std::string>{"", ""});
}

TEST_CASE("an unknown-flag error escapes the flag it quotes", "[known_failing][diagnostics][!shouldfail]")
{
    REQUIRE(misquoted_parts(flag_refusal(forging_text), 0, forging_text) == "");
}

TEST_CASE("an input error quotes printable text as it is", "[diagnostics]")
{
    REQUIRE(forged_parts(undeclared_refusal(printable_text), 1) == "");
    REQUIRE(undeclared_refusal(printable_text).find("'server/" + printable_text + "'") != std::string::npos);
    for(const std::string &message : {argument_refusal(printable_text), malformed_refusal(printable_text), flag_refusal(printable_text)})
        REQUIRE(misquoted_parts(message, 0, printable_text) == "");
}

TEST_CASE("the verdict on a message names each extra line, missing line and raw control", "[diagnostics]")
{
    REQUIRE(forged_parts("failed:\n  - a", 1) == "");
    REQUIRE(forged_parts("failed:\n  - a\n  - b", 1) == "extra line '  - b'; ");
    REQUIRE(forged_parts("failed", 1) == "missing line; ");
    for(const std::string control : {"\t", "\r", "\x7f", "\x9b", "\xc2\x9b", "\xe2\x80\xae"})
        REQUIRE(forged_parts("a" + control + "b", 0) == "raw control " + escaped_text(control) + "; ");
}

TEST_CASE("a message that escapes a value in part or leaves it out is judged misquoted", "[diagnostics]")
{
    const std::string c0_only = "x\\x1bc\\n  - forged\x7f\xc2\x9b\xe2\x80\xae";
    const std::string raw     = "raw control \\x7f; raw control \\xc2\\x9b; raw control \\xe2\\x80\\xae; ";
    REQUIRE(misquoted_parts("'" + nucleus::detail::displayed_text(forging_text) + "'", 0, forging_text) == "");
    REQUIRE(misquoted_parts("'" + c0_only + "'", 0, forging_text) == raw + "value not shown; ");
    REQUIRE(misquoted_parts("''", 0, forging_text) == "value not shown; ");
}
