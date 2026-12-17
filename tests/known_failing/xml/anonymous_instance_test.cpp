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

config_space keyed_server_space()
{
    return sealed_space({element("cluster", anchor::root()),
                         element("server", anchor::keyspace("cluster")),
                         primary_key_element("name", anchor::keyspace("cluster/server")),
                         element("port", anchor::keyspace("cluster/server"))});
}

std::string beside_an_anonymous_server(const std::string &server)
{
    return "<cluster><server><port>1</port></server>" + server + "</cluster>";
}

}

TEST_CASE("two anonymous instances of a keyed container never collapse", "[known_failing][xml][!shouldfail]")
{
    REQUIRE(accepted(keyed_server_space(), {beside_an_anonymous_server("<server><port>2</port></server>")}) == std::vector<std::string>{});
}

TEST_CASE("an anonymous instance of a keyed container loads alone and as the template of a named one", "[xml]")
{
    REQUIRE(outcomes(keyed_server_space(), beside_an_anonymous_server("")) == std::vector<std::string>(2, "loaded cluster/server/port=1"));
    REQUIRE(outcomes(keyed_server_space(), beside_an_anonymous_server("<server name=\"a\"><port>2</port></server>")) ==
            std::vector<std::string>(2, "loaded cluster/server/name=a cluster/server/port=2"));
}
