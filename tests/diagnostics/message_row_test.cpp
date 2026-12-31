#include "diagnostics/message_row.h"

#include "nucleus/utility/escaped_text.h"
#include "nucleus/utility/display_controls.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::message_test;

namespace {

constexpr std::array every_reach{reaching::any_text, reaching::one_line_text, reaching::path_text, reaching::xml_text, reaching::xml_name, reaching::printable_text, reaching::utf8_letters};

std::string raw_echo(const std::string &text)
{
    return "value '" + text + "' is refused";
}

std::string over_escaped(const std::string &text)
{
    return "value '" + escaped_text(text) + "' is refused";
}

std::string without_value(const std::string &)
{
    return "a value is refused";
}

std::string not_refused(const std::string &)
{
    return "";
}

std::string shown(const std::string &text)
{
    return "value '" + nucleus::detail::displayed_text(text) + "' is refused";
}

std::string shown_in_a_report(const std::string &text)
{
    return "refused:\n  - " + shown(text);
}

std::string faults(std::string (*provoked_with)(const std::string &), reaching texts, std::size_t reasons = 0)
{
    return faults_of({"a row", provoked_with, reasons, texts});
}

}

TEST_CASE("a row refuses a message that misquotes its text", "[diagnostics]")
{
    for(const reaching texts : {reaching::any_text, reaching::one_line_text, reaching::path_text, reaching::xml_text, reaching::xml_name})
        CHECK(faults(raw_echo, texts) != "");
    for(const reaching texts : every_reach)
    {
        CHECK(faults(over_escaped, texts) != "");
        CHECK(faults(without_value, texts) != "");
    }
}

TEST_CASE("a row refuses an absent message and a wrong number of lines", "[diagnostics]")
{
    CHECK(faults(not_refused, reaching::any_text) != "");
    CHECK(faults(shown_in_a_report, reaching::any_text) != "");
    CHECK(faults(shown, reaching::any_text, 1) != "");
}

TEST_CASE("a row accepts a message that shows its text", "[diagnostics]")
{
    for(const reaching texts : every_reach)
    {
        CHECK(faults(shown, texts) == "");
        CHECK(faults(shown_in_a_report, texts, 1) == "");
    }
}
