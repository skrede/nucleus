#include "diagnostics/message_row.h"
#include "diagnostics/merge_refusal_test_support.h"

#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"
#include "nucleus/capability.h"
#include "nucleus/config_space.h"
#include "nucleus/registration_policy.h"

#include "nucleus/argv/argv_emitter.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/diagnostics/conflict_report.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/tokenizer/tokenizer.h"
#include "nucleus/tokenizer/tree_tokenizer.h"
#include "nucleus/tokenizer/tokenizer_builder.h"

#include "nucleus/config_source/config_source.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <any>
#include <memory>
#include <string>
#include <vector>
#include <cstdint>
#include <utility>
#include <typeindex>
#include <string_view>

using namespace nucleus;
using namespace nucleus::message_test;

namespace {

// docs/api-extending.md: a reason of several lines reads as one, with its line breaks as escapes.
const std::string reason_of_three_lines = "first\nsecond\n  - third";
const std::string shown_reason          = "first\\nsecond\\n  - third";

class rejecting_policy final : public registration_policy
{
public:
    explicit rejecting_policy(std::string reason)
            : m_reason(std::move(reason))
    {
    }

    policy_verdict review(const registration_request &) override { return policy_verdict::reject(m_reason); }

private:
    std::string m_reason;
};

struct failing_source
{
    std::string reason;

    static capability_descriptor capabilities() { return {}; }

    config_source_result pull() const { return nucleus::unexpected(config_source_error{errc::unreadable_source, reason}); }
};

schema_element unconvertible(schema_element declared, const std::string &reason)
{
    declared.type_identity = std::type_index(typeid(std::int32_t));
    declared.converter     = [reason](std::string_view) -> expected<std::any, std::string>
    { return nucleus::unexpected(reason); };
    return declared;
}

std::string message_of(const registration_result &registered)
{
    return registered ? "" : registered.error().message;
}

registration_result rejected_for(const std::string &reason)
{
    config_space_builder builder;
    REQUIRE(builder.set_registration_policy(std::make_shared<rejecting_policy>(reason)));
    return builder.register_element(element("a", anchor::root()));
}

load_result converted(const std::string &reason)
{
    return known_failing::load_values(known_failing::sealed_space({unconvertible(element("a", anchor::root()), reason)}), {{"a", "1"}});
}

// The name of the selected instance stands in no document, so the emitter has to judge it.
std::string unwritten_name_refusal(const std::string &reason)
{
    const anchor      server = anchor::keyspace("server");
    const load_result loaded = known_failing::load_values(known_failing::sealed_space({element("server", anchor::root()), unconvertible(primary_key_element("name", server), reason), element("port", server)}),
                                                          {{"server/web/port", "80"}});
    REQUIRE(loaded);
    const auto rendered = argv::render_document(*loaded);
    return rendered ? "" : rendered.error().message;
}

std::string refusal_of_document(const std::string &path)
{
    load_options options;
    options.document_paths = {path};
    options.make_document  = [](const std::string &)
    { return source_handle(runtime_source({{"a", "1"}})); };
    return refusal(known_failing::sealed_space({unconvertible(element("a", anchor::root()), "failed")}), options);
}

std::string empty_resolver_refusal(const std::string &category, const std::string &field)
{
    tokenizer_builder host(category);
    host.add_field(field, {});
    const tokenizer      installed = std::move(host).build();
    config_space_builder builder;
    return message_of(builder.install_tokenizer(installed));
}

// The claims of a report whose space was named before and after it was built.
std::vector<claimant> naming_claims(const std::string &before, const std::string &after)
{
    config_space_builder builder;
    builder.name(before);
    REQUIRE(builder.build());
    builder.name(after);
    const std::vector<conflict_report> reports = builder.conflicts();
    REQUIRE(reports.size() == 1);
    REQUIRE(reports.front().size() == 2);
    return reports.front().claimants();
}

}

TEST_CASE("the reason of a host callable is shown", "[diagnostics]")
{
    check_rows({{"host text: the reason of a registration policy", [](const std::string &text)
                 { return message_of(rejected_for(text)); }, 0, reaching::any_text},
                {"host text: the reason of a converter", [](const std::string &text)
                 { return converted(text).error().message; }, 0, reaching::any_text},
                {"host text: the reason of a converter for an instance name", unwritten_name_refusal, 0, reaching::any_text},
                {"host text: the document of a value that does not convert", refusal_of_document, 0, reaching::any_text},
                {"host text: the error of a source", [](const std::string &text)
                 { return refusal(known_failing::sealed_space({element("a", anchor::root())}), {}, source_handle(failing_source{text})); }, 0, reaching::any_text}});
}

TEST_CASE("a reason of several lines is one line, under the code of its refusal", "[diagnostics]")
{
    const registration_result registered = rejected_for(reason_of_three_lines);
    REQUIRE_FALSE(registered);
    CHECK(registered.error().code == errc::rejected_registration);
    CHECK(registered.error().message == shown_reason);

    const load_result loaded = converted(reason_of_three_lines);
    REQUIRE_FALSE(loaded);
    CHECK(loaded.error().code == errc::failed_conversion);
    CHECK(loaded.error().message.find(": " + shown_reason + " (layer: ") != std::string::npos);
}

TEST_CASE("a registration that is refused shows the name it was given", "[diagnostics]")
{
    check_rows({{"registration: a malformed anchor", [](const std::string &text)
                 { return message_of(config_space_builder().register_element(element("a", anchor::keyspace(text + "//b")))); }, 0, reaching::any_text},
                {"registration: a reserved identity namespace", [](const std::string &text)
                 { return message_of(config_space_builder().register_identity_group(identity_group("nucleus" + text, anchor::root()).members({"a"}).field("b"))); }, 0, reaching::any_text},
                {"registration: the category of an empty tokenizer", [](const std::string &text)
                 { return empty_resolver_refusal(text, "a"); }, 0, reaching::any_text},
                {"registration: the field of an empty tokenizer", [](const std::string &text)
                 { return empty_resolver_refusal("host", text); }, 0, reaching::any_text},
                {"registration: the category of an empty tree tokenizer", [](const std::string &text)
                 { return message_of(config_space_builder().install_tree_tokenizer(tree_tokenizer(text, {}))); }, 0, reaching::any_text}});
}

TEST_CASE("a claim on the name of a built space shows the name", "[diagnostics]")
{
    check_rows({{"registration: the name that a space was built with", [](const std::string &text)
                 { return naming_claims(text, "b").front().location; }, 0, reaching::any_text},
                {"registration: a name given after the build", [](const std::string &text)
                 { return naming_claims("a", text).back().location; }, 0, reaching::any_text}});
}
