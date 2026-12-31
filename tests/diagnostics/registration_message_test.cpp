#include "diagnostics/message_row.h"
#include "diagnostics/registration_refusal_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/cli_flag.h"
#include "nucleus/schema/schema_registry.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::message_test;

namespace {

const anchor root   = anchor::root();
const anchor server = anchor::keyspace("server");

schema_element repeated(schema_element declared)
{
    declared.repeated = true;
    return declared;
}

std::string malformed_anchor_refusal(const std::string &text)
{
    schema_registry registry;
    const auto      attached = registry.attach(element(text, anchor::keyspace("a//b")));
    return attached ? "" : attached.error();
}

// The path declares its first segment too, so an element of that name can follow its child.
std::string refusal_above(const std::string &path, const schema_element &refused, const std::vector<schema_element> &beneath = {})
{
    config_space_builder builder;
    REQUIRE(builder.register_schema(path));
    for(const schema_element &declared : beneath)
        REQUIRE(builder.register_element(declared));
    return registration_refusal(builder.register_element(refused));
}

std::string path_refusal(const std::string &path, const std::vector<schema_element> &accepted = {})
{
    config_space_builder builder = builder_with(accepted);
    return registration_refusal(builder.register_schema(path));
}

std::string delimiter_refusal(const std::string &text)
{
    const auto parsed = cli_delimiter::parse("=" + text);
    return parsed ? "" : parsed.error();
}

}

TEST_CASE("an element that is refused for its position or flags is shown", "[diagnostics]")
{
    check_rows({{"element: a malformed keyspace anchor", malformed_anchor_refusal, 0, reaching::any_text},
                {"element: an undefined keyspace", [](const std::string &text)
                 { return element_refusal({}, element(text, server)); }, 0, reaching::any_text},
                {"element: a second primary key", [](const std::string &text)
                 { return element_refusal({identity_element("id", root)}, identity_element(text, root)); }, 0, reaching::any_text},
                {"element: a repeated primary key", [](const std::string &text)
                 { return element_refusal({}, repeated(identity_element(text, root))); }, 0, reaching::any_text},
                {"element: a repeated unique element", [](const std::string &text)
                 { return element_refusal({}, repeated(unique_element(text, root))); }, 0, reaching::any_text},
                {"element: a primary key beneath a repeated element", [](const std::string &text)
                 { return element_refusal({repeated_element(text, root)}, identity_element("id", anchor::keyspace(text))); }, 0, reaching::utf8_letters},
                {"element: a key reference to an unregistered group", [](const std::string &text)
                 { return element_refusal({}, keyref_element("ref", root, text)); }, 0, reaching::any_text},
                {"element: a path declared twice", [](const std::string &text)
                 { return element_refusal({element(text, root)}, element(text, root)); }, 0, reaching::utf8_letters},
                {"element: a unique element without a second value", [](const std::string &text)
                 { return build_refusal(builder_with({unique_element(text, root)})); }, 0, reaching::utf8_letters}});
}

TEST_CASE("an element that is refused for the order of declarations is shown", "[diagnostics]")
{
    check_rows({{"element: a repeated element above the primary key", [](const std::string &text)
                 { return refusal_above(text, repeated_element(text, root), {identity_element("id", anchor::keyspace(text))}); }, 0, reaching::utf8_letters},
                {"element: a required element above a declared path", [](const std::string &text)
                 { return refusal_above(text + "/port", required_element(text, root)); }, 0, reaching::utf8_letters},
                {"element: a required element above a new one", [](const std::string &text)
                 { return element_refusal({required_element(text, root)}, element("port", anchor::keyspace(text))); }, 0, reaching::utf8_letters},
                {"element: a new element beneath a required one", [](const std::string &text)
                 { return element_refusal({required_element("server", root)}, element(text, server)); }, 0, reaching::utf8_letters}});
}

TEST_CASE("a name, a schema path, an allowed value and a delimiter that are refused are shown", "[diagnostics]")
{
    check_rows({{"element: a digit-led name", [](const std::string &text)
                 { return element_refusal({}, element("1" + text, root)); }, 0, reaching::any_text},
                {"element: a malformed name", [](const std::string &text)
                 { return element_refusal({}, element(text, root)); }, 0, reaching::any_text},
                {"schema path: an empty segment", [](const std::string &text)
                 { return path_refusal(text + "//port"); }, 0, reaching::any_text},
                {"schema path: a malformed segment", [](const std::string &text)
                 { return path_refusal("server/" + text); }, 0, reaching::any_text},
                {"schema path: a path beneath a required element", [](const std::string &text)
                 { return path_refusal("server/" + text, {required_element("server", root)}); }, 0, reaching::utf8_letters},
                {"allowed value: a line break", [](const std::string &text)
                 { return element_refusal({}, enum_element("mode", root, {"fast", text + "\n"})); }, 0, reaching::any_text},
                {"delimiter: an equals sign", delimiter_refusal, 0, reaching::any_text}});
}
