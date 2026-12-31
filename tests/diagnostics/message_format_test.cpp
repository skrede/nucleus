#include "known_failing/diagnostics/forged_message.h"

#include "nucleus/detail/message_format.h"

#include "nucleus/utility/display_controls.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

using namespace nucleus;
using namespace nucleus::known_failing;

TEST_CASE("a message shows its text and leaves its numbers", "[diagnostics]")
{
    CHECK(nucleus::detail::message("{} {}", forging_text, 3) == nucleus::detail::displayed_text(forging_text) + " 3");
}

TEST_CASE("a message takes text in every form", "[diagnostics]")
{
    const std::string      owned    = "a\nb";
    const std::string_view borrowed = owned;
    CHECK(nucleus::detail::message("{} {} {} {} {}", owned, borrowed, "c\x1b", '/', 7U) == "a\\nb a\\nb c\\x1b / 7");
}

TEST_CASE("a message leaves printable text as it is", "[diagnostics]")
{
    CHECK(nucleus::detail::message("'{}'", printable_text) == "'" + printable_text + "'");
    CHECK(nucleus::detail::message("nothing quoted") == "nothing quoted");
}
