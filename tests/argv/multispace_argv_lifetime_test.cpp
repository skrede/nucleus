#include "nucleus/error.h"

#include "nucleus/argv/multispace_argv_source.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <string_view>

using namespace nucleus;

namespace {

multispace_argv_source::space_view view_of(multispace_argv_source &src, std::string_view name)
{
    auto view = src.for_space(name);
    REQUIRE(view);
    return std::move(view).value();
}

void require_only_x(multispace_argv_source::space_view &view)
{
    auto result = view.pull();
    REQUIRE(result);
    REQUIRE(result.value().entries.size() == 1);
    REQUIRE(result.value().entries[0].path == "x");
}

}

TEST_CASE("multispace_argv_source: a view outlives its destroyed source",
          "[multispace_argv][argv]")
{
    std::optional<multispace_argv_source> src(std::in_place, std::vector<std::string>{"--alpha-x=1"});
    src->register_space("alpha");
    auto view = view_of(*src, "alpha");
    src.reset();

    require_only_x(view);
}

TEST_CASE("multispace_argv_source: a view taken before its source is moved still pulls the flags",
          "[multispace_argv][argv]")
{
    multispace_argv_source src(std::vector<std::string>{"--alpha-x=1"});
    src.register_space("alpha");
    auto                         view = view_of(src, "alpha");
    const multispace_argv_source moved(std::move(src));

    require_only_x(view);
}

TEST_CASE("multispace_argv_source: a space registered on the moved-to source reaches earlier views",
          "[multispace_argv][argv]")
{
    multispace_argv_source src(std::vector<std::string>{"--alpha-x=1", "--beta-y=2"});
    src.register_space("alpha");
    auto                   view = view_of(src, "alpha");
    multispace_argv_source moved(std::move(src));
    moved.register_space("beta");

    require_only_x(view);
}

TEST_CASE("multispace_argv_source: a copy is independent of the original and its views",
          "[multispace_argv][argv]")
{
    multispace_argv_source original(std::vector<std::string>{"--alpha-x=1", "--beta-y=2"});
    original.register_space("alpha");
    auto                   original_view = view_of(original, "alpha");
    multispace_argv_source copy(original);
    copy.register_space("beta");

    auto refused = original_view.pull();
    REQUIRE_FALSE(refused);
    REQUIRE(refused.error().code == errc::schema_violation);
    REQUIRE(refused.error().message.find("'--beta-y=2'") != std::string::npos);
    REQUIRE(refused.error().message.ends_with("registered spaces: alpha"));

    auto copy_view = view_of(copy, "alpha");
    require_only_x(copy_view);
}

TEST_CASE("multispace_argv_source: copy-assignment replaces what existing views read",
          "[multispace_argv][argv]")
{
    multispace_argv_source target(std::vector<std::string>{"--alpha-y=2", "--alpha-z=3"});
    target.register_space("alpha");
    auto                   view = view_of(target, "alpha");
    multispace_argv_source replacement(std::vector<std::string>{"--alpha-x=1", "--beta-y=2"});
    replacement.register_space("alpha").register_space("beta");

    target = replacement;

    require_only_x(view);
}

TEST_CASE("multispace_argv_source: move-assignment leaves existing views on the tokens they had",
          "[multispace_argv][argv]")
{
    multispace_argv_source target(std::vector<std::string>{"--alpha-x=1"});
    target.register_space("alpha");
    auto                   view = view_of(target, "alpha");
    multispace_argv_source replacement(std::vector<std::string>{"--alpha-y=2", "--beta-z=3"});
    replacement.register_space("alpha");

    target = std::move(replacement);
    target.register_space("beta");

    require_only_x(view);
    auto fresh = view_of(target, "alpha").pull();
    REQUIRE(fresh);
    REQUIRE(fresh.value().entries.size() == 1);
    REQUIRE(fresh.value().entries[0].path == "y");
}

TEST_CASE("multispace_argv_source: a moved-from source behaves as an empty one",
          "[multispace_argv][argv]")
{
    multispace_argv_source src(std::vector<std::string>{"--alpha-x=1"});
    src.register_space("alpha");
    const multispace_argv_source moved(std::move(src));

    auto refused = src.for_space("alpha"); // NOLINT(bugprone-use-after-move)
    REQUIRE_FALSE(refused);
    REQUIRE(refused.error().code == errc::malformed_source);
    REQUIRE(refused.error().message.find("is not a registered space name") != std::string::npos);

    src.register_space("alpha");
    auto view   = view_of(src, "alpha");
    auto result = view.pull();
    REQUIRE(result);
    REQUIRE(result.value().entries.empty());
}

TEST_CASE("multispace_argv_source: a moved-from view refuses to pull",
          "[multispace_argv][argv]")
{
    multispace_argv_source src(std::vector<std::string>{"--alpha-x=1"});
    src.register_space("alpha");
    auto view  = view_of(src, "alpha");
    auto moved = std::move(view);

    auto refused = view.pull(); // NOLINT(bugprone-use-after-move)
    REQUIRE_FALSE(refused);
    REQUIRE(refused.error().code == errc::unreadable_source);
    require_only_x(moved);
}
