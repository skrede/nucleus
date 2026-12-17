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

namespace {

const std::string declared_entity = "<!DOCTYPE server [<!ENTITY name \"b\">]>";

config_space server_space()
{
    return sealed_space({element("server", anchor::root()), element("host", anchor::keyspace("server"))});
}

std::string host_element(const std::string &content)
{
    return "<server><host>" + content + "</host></server>";
}

std::string host_attribute(const std::string &content)
{
    return "<server host=\"" + content + "\"/>";
}

}

TEST_CASE("a reference to a non-XML character is refused", "[known_failing][xml][!shouldfail]")
{
    const std::vector<std::string> texts{host_element("a&#0;b"), host_attribute("&#0;b"), host_element("a&#1;b"),
                                         host_element("a&#xFFFE;b"), host_element("a&#xD800;b"), host_element("a&#x110000;b")};
    REQUIRE(accepted(server_space(), texts) == std::vector<std::string>{});
}

TEST_CASE("a reference to an XML character loads and a reference in CDATA stays text", "[xml]")
{
    for(const std::string &text : {host_element("a&#13;b"), host_attribute("a&#13;b")})
        REQUIRE(outcomes(server_space(), text) == std::vector<std::string>(2, "loaded server/host=a\\rb"));
    REQUIRE(outcomes(server_space(), host_element("<![CDATA[a&#0;b]]>")) == std::vector<std::string>(2, "loaded server/host=a&#0;b"));
}

TEST_CASE("a reference to an unknown entity is refused", "[known_failing][xml][!shouldfail]")
{
    const std::vector<std::string> texts{host_element("&name;"), host_attribute("&name;"), declared_entity + host_element("&name;")};
    REQUIRE(accepted(server_space(), texts) == std::vector<std::string>{});
}

TEST_CASE("a reference to a predefined entity loads as its character", "[xml]")
{
    const std::string predefined = "&amp;&lt;&gt;&quot;&apos;";
    for(const std::string &text : {host_element(predefined), host_attribute(predefined), declared_entity + host_element(predefined)})
        REQUIRE(outcomes(server_space(), text) == std::vector<std::string>(2, "loaded server/host=&<>\"'"));
}
