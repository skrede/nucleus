#include "diagnostics/message_row.h"

#include "support/builder_result_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"
#include "nucleus/config_node.h"
#include "nucleus/config_space.h"

#include "nucleus/query/query.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <string>
#include <cstdint>
#include <utility>

using namespace nucleus;
using namespace nucleus::message_test;

namespace {

using content = std::map<std::string, std::string>;

config holding(content held)
{
    auto made = config::from_values(std::move(held));
    REQUIRE(made);
    return std::move(made).value();
}

template<typename T>
std::string refusal(const expected<T, error> &result)
{
    return result ? "" : result.error().message;
}

std::string single_refusal(content held, const std::string &path)
{
    return refusal(holding(std::move(held)).get_as<std::int32_t>(path));
}

std::string gathered_refusal(content held, const std::string &path)
{
    return refusal(holding(std::move(held)).get_all_as<std::int32_t>(path));
}

// server[] / name names the servers, and route / target refers to one of them.
config_space referring_space()
{
    config_space_builder builder;
    REQUIRE(builder.register_element(repeated_element("server", anchor::root())));
    REQUIRE(builder.register_element(element("name", anchor::keyspace("server"))));
    REQUIRE(builder.register_identity_group(identity_group("servers", anchor::root()).members({"server"}).field("name")));
    REQUIRE(builder.register_element(element("route", anchor::root())));
    REQUIRE(builder.register_element(keyref_element("target", anchor::keyspace("route"), "servers")));
    return builder_result_test::built(builder);
}

std::string follow_refusal(content held, const std::string &path)
{
    const config held_values = holding(std::move(held));
    return refusal(follow_keyref(config_node(&held_values, path), referring_space().query_context()));
}

}

TEST_CASE("a path that a config does not answer is shown", "[diagnostics]")
{
    check_rows({{"config: an absent value", [](const std::string &text)
                 { return single_refusal({}, text); }, 0, reaching::any_text},
                {"config: a value without a converter", [](const std::string &text)
                 { return single_refusal({{text, "1"}}, text); }, 0, reaching::one_line_text},
                {"config: a path without the index of its container", [](const std::string &text)
                 { return single_refusal({{text + "[0]/port", "1"}}, text + "/port"); }, 0, reaching::one_line_text},
                {"config: absent values", [](const std::string &text)
                 { return gathered_refusal({}, text); }, 0, reaching::any_text},
                {"config: values without a converter", [](const std::string &text)
                 { return gathered_refusal({{text + "[0]", "1"}}, text); }, 0, reaching::one_line_text},
                {"config: a node of no config", [](const std::string &text)
                 { return refusal(config_node(nullptr, text).as<std::int32_t>()); }, 0, reaching::any_text}});
}

TEST_CASE("a path that no config can hold is shown", "[diagnostics]")
{
    check_rows({{"config: a path that no flat record can spell", [](const std::string &text)
                 { return refusal(config::from_values({{text + "=", "1"}})); }, 0, reaching::any_text},
                {"config: a malformed path", [](const std::string &text)
                 { return refusal(config::from_values({{text + "//a", "1"}})); }, 0, reaching::one_line_text}});
}

TEST_CASE("a key reference that cannot be followed is shown", "[diagnostics][keyref]")
{
    check_rows({{"keyref follow: a value without a target", [](const std::string &text)
                 { return follow_refusal({{"route/target", text}}, "route/target"); }, 0, reaching::any_text},
                {"keyref follow: a value with two targets", [](const std::string &text)
                 { return follow_refusal({{"route/target", text}, {"server[0]/name", text}, {"server[1]/name", text}}, "route/target"); }, 0, reaching::any_text},
                {"keyref follow: a node without a value", [](const std::string &text)
                 { return follow_refusal({}, text); }, 0, reaching::any_text},
                {"keyref follow: a node that is no key reference", [](const std::string &text)
                 { return follow_refusal({{text, "a"}}, text); }, 0, reaching::one_line_text}});
}
