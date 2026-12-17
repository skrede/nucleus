#include "support/builder_result_test_support.h"

#include "nucleus/query/schema_query_context.h"

#include "nucleus/keyspace/key_path.h"

#include "nucleus/completion/completion.h"

#include "nucleus/config_source/source_stack.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <utility>
#include <type_traits>

namespace {

static_assert(std::is_nothrow_move_constructible_v<nucleus::config_space>);
static_assert(std::is_nothrow_move_assignable_v<nucleus::config_space>);

nucleus::config_space named_space()
{
    nucleus::config_space_builder builder;
    builder.name("svc");
    REQUIRE(builder.register_schema("server/port"));
    return nucleus::builder_result_test::built(builder);
}

std::string completion_of(const nucleus::config_space &space)
{
    auto script = space.generate_completion(nucleus::shell::bash, "prog");
    REQUIRE(script);
    return std::move(script).value();
}

void require_empty(const nucleus::config_space &space)
{
    const nucleus::config_space empty;
    CHECK(space.schema_count() == empty.schema_count());
    CHECK(space.tokenizer_count() == empty.tokenizer_count());
    CHECK(space.converter_count() == empty.converter_count());
    CHECK(space.space_name() == empty.space_name());
    CHECK(space.conflicts().size() == empty.conflicts().size());
    CHECK(space.schema_elements().size() == empty.schema_elements().size());
    CHECK(space.generate_help("prog") == empty.generate_help("prog"));
    CHECK(completion_of(space) == completion_of(empty));
    CHECK(space.query_context().role_of("server/port") == empty.query_context().role_of("server/port"));
    CHECK_FALSE(nucleus::recognizer_of(space)(nucleus::key_path::parse("server/port").value()));
}

void require_moved_from(const nucleus::error &refusal)
{
    CHECK(refusal.code == nucleus::errc::sealed_builder);
    CHECK(refusal.message.find("moved from") != std::string::npos);
}

nucleus::source_stack undeclared_key()
{
    return nucleus::source_stack{nucleus::runtime_source({{"undeclared/key", "1"}})};
}

void require_refusal(const nucleus::config_space &space)
{
    const auto checked = nucleus::check_capabilities(space, undeclared_key());
    REQUIRE_FALSE(checked);
    require_moved_from(checked.error());
    const auto loaded = nucleus::load_config(space, undeclared_key());
    REQUIRE_FALSE(loaded);
    require_moved_from(loaded.error());
    const auto rebuilt = space.expand().build();
    REQUIRE_FALSE(rebuilt);
    require_moved_from(rebuilt.error());
}

}

TEST_CASE("a space moved from by construction reads as empty and refuses to load", "[space]")
{
    nucleus::config_space       space = named_space();
    const nucleus::config_space taken(std::move(space));

    CHECK(taken.schema_count() == 1);
    CHECK(taken.space_name() == "svc");
    // NOLINTNEXTLINE(bugprone-use-after-move): the moved-from space is the object under test
    require_empty(space);
    require_refusal(space);
}

TEST_CASE("a space moved from by assignment reads as empty and refuses to load", "[space]")
{
    nucleus::config_space space = named_space();
    nucleus::config_space taken;
    taken = std::move(space);

    CHECK(taken.schema_count() == 1);
    // NOLINTNEXTLINE(bugprone-use-after-move): the moved-from space is the object under test
    require_empty(space);
    require_refusal(space);
}

TEST_CASE("a copy of a moved-from space refuses to load", "[space]")
{
    nucleus::config_space       space = named_space();
    const nucleus::config_space taken(std::move(space));
    // NOLINTNEXTLINE(bugprone-use-after-move): the moved-from space is the object under test
    const nucleus::config_space copy(space);
    require_refusal(copy);

    nucleus::config_space assigned;
    assigned = space;
    require_refusal(assigned);
}

TEST_CASE("moving a moved-from space on leaves both ends refusing to load", "[space]")
{
    nucleus::config_space       space = named_space();
    const nucleus::config_space taken(std::move(space));
    // NOLINTNEXTLINE(bugprone-use-after-move): the moved-from space is the object under test
    const nucleus::config_space next(std::move(space));
    require_refusal(next);
    // NOLINTNEXTLINE(bugprone-use-after-move): the moved-from space is the object under test
    require_refusal(space);
}

TEST_CASE("a moved-from space loads again once another space is assigned to it", "[space]")
{
    nucleus::config_space       space = named_space();
    const nucleus::config_space taken(std::move(space));
    space = taken;

    CHECK(nucleus::load_config(space, nucleus::source_stack{}).has_value());
    CHECK_FALSE(nucleus::load_config(space, undeclared_key()).has_value());
}

TEST_CASE("a default-constructed space still loads without a content gate", "[space]")
{
    const nucleus::config_space space;
    CHECK(nucleus::check_capabilities(space, undeclared_key()).has_value());
    CHECK(nucleus::load_config(space, undeclared_key()).has_value());
}

TEST_CASE("a space move-assigned to itself keeps its content", "[space]")
{
    nucleus::config_space  space = named_space();
    nucleus::config_space &alias = space;
    space                        = std::move(alias);

    // NOLINTNEXTLINE(bugprone-use-after-move): self-move must keep the content
    CHECK(space.schema_count() == 1);
    CHECK(space.space_name() == "svc");
}

TEST_CASE("a moved-to space still recognizes its keys", "[space]")
{
    nucleus::config_space       space = named_space();
    const nucleus::config_space taken(std::move(space));
    const auto                  recognizes = nucleus::recognizer_of(taken);

    CHECK(recognizes(nucleus::key_path::parse("server/port").value()));
    CHECK_FALSE(recognizes(nucleus::key_path::parse("server/host").value()));
}
