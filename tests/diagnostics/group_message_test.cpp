#include "diagnostics/message_row.h"
#include "diagnostics/registration_refusal_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"
#include "nucleus/schema/constraint_group.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::message_test;

namespace {

const anchor root    = anchor::root();
const anchor server  = anchor::keyspace("server");
const anchor nowhere = anchor::keyspace("nowhere");

config_space_builder server_with_id()
{
    return builder_with({element("server", root), element("id", server)});
}

std::string constraint_refusal(const constraint_group &refused)
{
    config_space_builder builder = server_with_id();
    return registration_refusal(builder.register_constraint_group(refused));
}

std::string identity_refusal(const identity_group_spec &refused)
{
    config_space_builder builder = server_with_id();
    return registration_refusal(builder.register_identity_group(refused));
}

std::string taken_name_refusal(const std::string &text)
{
    const identity_group_spec group   = identity_group(text, root).members({"server"}).field("id");
    config_space_builder      builder = server_with_id();
    REQUIRE(builder.register_identity_group(group));
    return registration_refusal(builder.register_identity_group(group));
}

schema_element keyed(schema_element declared)
{
    return merging(std::move(declared), merge_mode::replace_by_key);
}

std::string nested_merge_refusal(const std::string &text)
{
    const anchor         site    = anchor::keyspace("site");
    config_space_builder builder = builder_with({keyed(repeated_element("site", root)), element("id", site),
                                                 keyed(repeated_element(text, site)), element("id", anchor::keyspace("site/" + text))});
    REQUIRE(builder.register_identity_group(identity_group("sites", root).members({"site"}).field("id")));
    REQUIRE(builder.register_identity_group(identity_group("inner", site).members({text}).field("id")));
    return build_refusal(std::move(builder));
}

}

TEST_CASE("a constraint group that is refused is shown", "[diagnostics]")
{
    check_rows({{"constraint group: an undeclared member", [](const std::string &text)
                 { return constraint_refusal(exclusion_group("g", server).members({text}).at_most(1)); }, 0, reaching::any_text},
                {"constraint group: no members", [](const std::string &text)
                 { return constraint_refusal(exclusion_group(text, server).at_most(1)); }, 0, reaching::any_text},
                {"constraint group: a bound above the number of members", [](const std::string &text)
                 { return constraint_refusal(exclusion_group(text, server).members({"id"}).at_least(2)); }, 0, reaching::any_text},
                {"constraint group: an undefined keyspace", [](const std::string &text)
                 { return constraint_refusal(exclusion_group(text, nowhere).members({"id"}).at_most(1)); }, 0, reaching::any_text}});
}

TEST_CASE("an identity group that is refused is shown", "[diagnostics]")
{
    check_rows({{"identity group: a member without the field", [](const std::string &text)
                 { return identity_refusal(identity_group("g", root).members({text}).field("id")); }, 0, reaching::any_text},
                {"identity group: a member listed twice", [](const std::string &text)
                 { return identity_refusal(identity_group("g", root).members({text, text}).field("id")); }, 0, reaching::any_text},
                {"identity group: a name already taken", taken_name_refusal, 0, reaching::any_text},
                {"identity group: an undefined keyspace", [](const std::string &text)
                 { return identity_refusal(identity_group(text, nowhere).members({"server"}).field("id")); }, 0, reaching::any_text},
                {"identity group: no members", [](const std::string &text)
                 { return identity_refusal(identity_group(text, root).field("id")); }, 0, reaching::any_text},
                {"identity group: no identifier field", [](const std::string &text)
                 { return identity_refusal(identity_group(text, root).members({"server"}).field("")); }, 0, reaching::any_text}});
}

TEST_CASE("an element whose merge mode is refused is shown", "[diagnostics]")
{
    check_rows({{"merge mode: no merge key", [](const std::string &text)
                 { return build_refusal(builder_with({keyed(repeated_element(text, root))})); }, 0, reaching::utf8_letters},
                {"merge mode: an element that does not repeat", [](const std::string &text)
                 { return build_refusal(builder_with({keyed(element(text, root))})); }, 0, reaching::utf8_letters},
                {"merge mode: a collection inside a keyed one", nested_merge_refusal, 0, reaching::utf8_letters}});
}
