#ifndef HPP_GUARD_NUCLEUS_TESTS_KNOWN_FAILING_LOAD_TEST_SUPPORT_H
#define HPP_GUARD_NUCLEUS_TESTS_KNOWN_FAILING_LOAD_TEST_SUPPORT_H

#include "support/builder_result_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/schema.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

namespace nucleus::known_failing {

inline config_space sealed_space(const std::vector<schema_element> &elements)
{
    config_space_builder builder;
    for(const schema_element &element : elements)
        REQUIRE(builder.register_element(element));
    return builder_result_test::built(builder);
}

inline load_result load_values(const config_space &space, std::vector<std::pair<std::string, std::string>> values, const load_options &options = {})
{
    return load_config(space, source_stack{runtime_source(std::move(values))}, options);
}

// The name of the error code, or every leaf that loaded, so a pin prints what came through in place of the refusal.
inline std::string outcome(const load_result &result)
{
    if(!result)
        return std::string(to_string(result.error().code));
    std::string text = "loaded";
    for(const std::string &path : result->keys())
        text += " " + path + "=" + result->get(path).value_or("");
    return text;
}

// As `outcome`, with the message a user would see after the code name of a refusal.
inline std::string outcome_with_reason(const load_result &result)
{
    if(!result)
        return std::string(to_string(result.error().code)) + ": " + result.error().message;
    return outcome(result);
}

// A refusal counts only as a schema violation whose message holds the misspelled segment. Every other message is returned.
inline std::string verdict_on_misspelled(const std::string &segment, const load_result &result)
{
    if(result)
        return outcome(result);
    const bool named = result.error().code == errc::schema_violation && result.error().message.find(segment) != std::string::npos;
    return named ? "refused, naming " + segment : result.error().message;
}

}

#endif
