#include "known_failing/diagnostics/forged_message.h"

#include "known_failing/load_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/argv/argv_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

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
    REQUIRE(forged_parts(argument_refusal(forging_text), 0) == "");
}

TEST_CASE("a key-path error escapes the path it quotes", "[known_failing][diagnostics][!shouldfail]")
{
    const std::vector<std::string> verdicts{forged_parts(malformed_refusal(forging_text), 0), forged_parts(undeclared_refusal(forging_text), 1)};
    REQUIRE(verdicts == std::vector<std::string>{"", ""});
}

TEST_CASE("an unknown-flag error escapes the flag it quotes", "[known_failing][diagnostics][!shouldfail]")
{
    REQUIRE(forged_parts(flag_refusal(forging_text), 0) == "");
}

TEST_CASE("an input error quotes printable text as it is", "[diagnostics]")
{
    REQUIRE(forged_parts(undeclared_refusal(printable_text), 1) == "");
    REQUIRE(undeclared_refusal(printable_text).find("'server/" + printable_text + "'") != std::string::npos);
    for(const std::string &message : {argument_refusal(printable_text), malformed_refusal(printable_text), flag_refusal(printable_text)})
    {
        REQUIRE(forged_parts(message, 0) == "");
        REQUIRE(message.find(printable_text) != std::string::npos);
    }
}

TEST_CASE("the verdict on a message names each extra line, missing line and raw control", "[diagnostics]")
{
    REQUIRE(forged_parts("failed:\n  - a", 1) == "");
    REQUIRE(forged_parts("failed:\n  - a\n  - b", 1) == "extra line '  - b'; ");
    REQUIRE(forged_parts("failed", 1) == "missing line; ");
    for(const std::string control : {"\t", "\r", "\x7f", "\x9b", "\xc2\x9b", "\xe2\x80\xae"})
        REQUIRE(forged_parts("a" + control + "b", 0) == "raw control " + escaped_text(control) + "; ");
}
