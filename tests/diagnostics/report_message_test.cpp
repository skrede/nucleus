#include "diagnostics/message_row.h"
#include "diagnostics/captured_log.h"

#include "nucleus/error.h"
#include "nucleus/identity.h"
#include "nucleus/capability.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/diagnostics/conflict_report.h"

#include "nucleus/config_source/feature_gate.h"
#include "nucleus/config_source/source_handle.h"
#include "nucleus/config_source/extension_registry.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>
#include <initializer_list>

using namespace nucleus;
using namespace nucleus::message_test;

namespace {

std::string described(const std::string &key, const std::string &location)
{
    return conflict_report(key).add({location, owner_token{}}).add({"a second claim", owner_token{}}).describe();
}

// The refusal of a source without the capability, or the note on what goes without it, which is also the only line of the log.
std::string outcome_of(const gate_result &gated, const captured_log &log)
{
    if(!gated)
        return gated.error().message;
    REQUIRE(gated->degraded.size() == 1);
    CHECK(gated->degraded.front().note == log.only_line());
    return gated->degraded.front().note;
}

std::string source_outcome(const std::string &consumer, const std::string &source, requirement_strength strength)
{
    captured_log log;
    return outcome_of(gate_features(consumer, source, {}, {{capability::nesting, strength}}, log), log);
}

std::string stack_outcome(const std::string &consumer, const std::string &layer, requirement_strength strength)
{
    captured_log log;
    return outcome_of(gate_stack(consumer, {{"flags", {}}, {layer, {}}}, {{capability::nesting, strength}}, log), log);
}

std::string claim_refusal(std::initializer_list<std::string_view> before, std::initializer_list<std::string_view> after)
{
    const parser_factory factory = [](const std::string &)
    { return source_handle(runtime_source()); };
    extension_registry registry;
    REQUIRE(registry.claim(before, factory));
    const extension_result claimed = registry.claim(after, factory);
    return claimed ? "" : claimed.error().message;
}

}

TEST_CASE("a conflict report has one line for the key, each claim and the closing remark", "[diagnostics][conflict]")
{
    check_rows({{"conflict report: the key", [](const std::string &text)
                 { return described(text, "a first claim"); }, 3, reaching::any_text},
                {"conflict report: the location of a claim", [](const std::string &text)
                 { return described("a", text); }, 3, reaching::any_text}});
}

TEST_CASE("a capability that is missing shows who asks and who lacks it", "[diagnostics][capability]")
{
    check_rows({{"capability: the consumer that requires it of a source", [](const std::string &text)
                 { return source_outcome(text, "env", requirement_strength::required); }, 0, reaching::any_text},
                {"capability: the source that lacks a required one", [](const std::string &text)
                 { return source_outcome("schema", text, requirement_strength::required); }, 0, reaching::any_text},
                {"capability: the consumer that goes without a source's", [](const std::string &text)
                 { return source_outcome(text, "env", requirement_strength::optional); }, 0, reaching::any_text},
                {"capability: the source that lacks an optional one", [](const std::string &text)
                 { return source_outcome("schema", text, requirement_strength::optional); }, 0, reaching::any_text},
                {"capability: the consumer that requires it of a stack", [](const std::string &text)
                 { return stack_outcome(text, "env", requirement_strength::required); }, 0, reaching::any_text},
                {"capability: the layer that lacks a required one", [](const std::string &text)
                 { return stack_outcome("schema", text, requirement_strength::required); }, 0, reaching::any_text},
                {"capability: the consumer that goes without a stack's", [](const std::string &text)
                 { return stack_outcome(text, "env", requirement_strength::optional); }, 0, reaching::any_text}});
}

TEST_CASE("an extension that is claimed twice is shown", "[diagnostics][extension]")
{
    check_rows({{"extension: claimed by two parsers", [](const std::string &text)
                 { return claim_refusal({text}, {text}); }, 0, reaching::any_text},
                {"extension: claimed twice in one registration", [](const std::string &text)
                 { return claim_refusal({}, {text, text}); }, 0, reaching::any_text}});
}
