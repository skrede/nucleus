#include "known_failing/xml/entry_points.h"

#include "known_failing/load_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::known_failing;
using namespace std::string_literals;

namespace {

const std::string server_document = "<server><host>a</host></server>";

config_space server_space()
{
    return sealed_space({element("server", anchor::root()), element("host", anchor::keyspace("server"))});
}

}

TEST_CASE("text outside the root element is refused", "[known_failing][xml][!shouldfail]")
{
    REQUIRE(accepted(server_space(), {"text" + server_document, server_document + "text"}) == std::vector<std::string>{});
}

TEST_CASE("comments and processing instructions outside the root element load", "[xml]")
{
    const std::string outside = "<!-- text --><?target text?>\r\n";
    REQUIRE(outcomes(server_space(), outside + server_document + outside) == std::vector<std::string>(2, "loaded server/host=a"));
}

TEST_CASE("a raw NUL byte after the root element is refused", "[known_failing][xml][!shouldfail]")
{
    const std::vector<std::vector<std::string>> refusals{outcomes(server_space(), server_document + "\0<server><host>b</host></server>"s),
                                                         outcomes(server_space(), server_document + "\0"s)};
    REQUIRE(refusals == std::vector<std::vector<std::string>>(2, {"malformed_source", "malformed_source"}));
}

TEST_CASE("a raw NUL byte inside a value is refused and a line end after the root is not", "[xml]")
{
    REQUIRE(outcomes(server_space(), "<server><host>a\0b</host></server>"s) == std::vector<std::string>(2, "malformed_source"));
    REQUIRE(outcomes(server_space(), server_document + "\n") == std::vector<std::string>(2, "loaded server/host=a"));
}
