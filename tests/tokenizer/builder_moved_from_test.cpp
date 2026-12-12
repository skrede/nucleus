#include "support/builder_result_test_support.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/converters.h"
#include "nucleus/schema/identity_group.h"
#include "nucleus/schema/constraint_group.h"

#include "nucleus/tokenizer/tree_tokenizer.h"
#include "nucleus/tokenizer/tokenizer_builder.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstdint>
#include <utility>

namespace {

using nucleus::anchor;

void require_moved_refusal(const nucleus::registration_result &result, const std::string &op)
{
    REQUIRE_FALSE(result);
    CHECK(result.error().code == nucleus::errc::sealed_builder);
    CHECK(result.error().message.find(op) != std::string::npos);
    CHECK(result.error().message.find("moved from") != std::string::npos);
}

nucleus::token_result empty_answer(const nucleus::tree_access &)
{
    return nucleus::token_result(std::string());
}

}

TEST_CASE("a moved-from builder refuses every schema registration", "[builder]")
{
    nucleus::config_space_builder       builder;
    const nucleus::config_space_builder taken(std::move(builder));

    // NOLINTBEGIN(bugprone-use-after-move): the moved-from builder is the object under test
    require_moved_refusal(builder.set_registration_policy(nullptr), "set_registration_policy");
    require_moved_refusal(builder.register_schema("late"), "register_schema");
    require_moved_refusal(builder.register_element(nucleus::element("late", anchor::root())), "register_element");
    require_moved_refusal(builder.register_constraint_group(nucleus::exclusion_group("policy", anchor::keyspace("server"))
                                                                    .members({"eager"})
                                                                    .at_most(1)),
                          "register_constraint_group");
    require_moved_refusal(builder.register_identity_group(nucleus::identity_group("names", anchor::keyspace("server"))
                                                                  .members({"worker"})
                                                                  .field("name")),
                          "register_identity_group");
    // NOLINTEND(bugprone-use-after-move)
}

TEST_CASE("a moved-from builder refuses every tokenizer and converter registration", "[builder]")
{
    nucleus::config_space_builder       builder;
    const nucleus::config_space_builder taken(std::move(builder));

    // NOLINTBEGIN(bugprone-use-after-move): the moved-from builder is the object under test
    require_moved_refusal(builder.register_tokenizer("late"), "register_tokenizer");
    require_moved_refusal(builder.install_tokenizer(nucleus::tokenizer_builder("late").build()), "install_tokenizer");
    require_moved_refusal(builder.install_tree_tokenizer(nucleus::tree_tokenizer("hosts", empty_answer)),
                          "install_tree_tokenizer");
    require_moved_refusal(builder.register_converter<std::int64_t>(nucleus::make_scalar_converter<std::int64_t>()),
                          "register_converter");
    // NOLINTEND(bugprone-use-after-move)
}

TEST_CASE("a builder moved from by assignment refuses build()", "[builder]")
{
    nucleus::config_space_builder builder;
    REQUIRE(builder.register_schema("server"));
    nucleus::config_space_builder taken;
    taken = std::move(builder);

    const auto sealed = builder.build(); // NOLINT(bugprone-use-after-move)
    REQUIRE_FALSE(sealed);
    CHECK(sealed.error().code == nucleus::errc::sealed_builder);
    CHECK(sealed.error().message == "build() is not allowed: the builder was moved from");
    CHECK(nucleus::builder_result_test::built(taken).schema_count() == 1);
}

TEST_CASE("a moved-from builder reads as empty and ignores name()", "[builder]")
{
    nucleus::config_space_builder builder;
    REQUIRE(builder.register_schema("server"));
    const nucleus::config_space_builder taken(std::move(builder));

    // NOLINTBEGIN(bugprone-use-after-move): the moved-from builder is the object under test
    CHECK(builder.schema_count() == 0);
    CHECK(builder.tokenizer_count() == 0);
    CHECK(builder.converter_count() == 0);
    CHECK(&builder.name("late") == &builder);
    CHECK(builder.conflicts().empty());
    // NOLINTEND(bugprone-use-after-move)
    CHECK(taken.schema_count() == 1);
}

TEST_CASE("a moved-from builder that is assigned a fresh one registers again", "[builder]")
{
    nucleus::config_space_builder       builder;
    const nucleus::config_space_builder taken(std::move(builder));

    builder = nucleus::config_space_builder(); // NOLINT(bugprone-use-after-move)
    REQUIRE(builder.register_schema("server"));
    CHECK(nucleus::builder_result_test::built(builder).schema_count() == 1);
}

TEST_CASE("a built and a moved-from builder refuse with distinct messages", "[builder]")
{
    nucleus::config_space_builder spent;
    (void)nucleus::builder_result_test::built(spent);
    nucleus::config_space_builder       moved;
    const nucleus::config_space_builder taken(std::move(moved));

    const nucleus::registration_result after_build = spent.register_schema("late");
    const nucleus::registration_result after_move  = moved.register_schema("late"); // NOLINT(bugprone-use-after-move)
    REQUIRE_FALSE(after_build);
    REQUIRE_FALSE(after_move);
    CHECK(after_build.error().code == nucleus::errc::sealed_builder);
    CHECK(after_move.error().code == nucleus::errc::sealed_builder);
    CHECK(after_build.error().message == "register_schema is not allowed: the builder has already been built");
    CHECK(after_move.error().message == "register_schema is not allowed: the builder was moved from");
}
