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

config_space cluster_space()
{
    return sealed_space({element("cluster", anchor::root()),
                         element("host", anchor::keyspace("cluster")),
                         repeated_element("tag", anchor::keyspace("cluster")),
                         element("server", anchor::keyspace("cluster")),
                         element("port", anchor::keyspace("cluster/server")),
                         repeated_element("node", anchor::keyspace("cluster")),
                         element("port", anchor::keyspace("cluster/node"))});
}

// The texts accepted under the declared schema, then those accepted under an empty one.
std::vector<std::vector<std::string>> accepted_by_schema(const std::string &text)
{
    return {accepted(cluster_space(), {text}), accepted(sealed_space({}), {text})};
}

}

TEST_CASE("duplicate non-repeated leaves are refused", "[known_failing][xml][!shouldfail]")
{
    REQUIRE(accepted_by_schema("<cluster><host>a</host><host>b</host></cluster>") == std::vector<std::vector<std::string>>(2));
}

TEST_CASE("every sibling of a repeated leaf loads", "[xml]")
{
    REQUIRE(outcomes(cluster_space(), "<cluster><host>a</host><tag>b</tag><tag>c</tag></cluster>") ==
            std::vector<std::string>(2, "loaded cluster/host=a cluster/tag[0]=b cluster/tag[1]=c"));
}

TEST_CASE("an attribute and a child of one name are refused", "[known_failing][xml][!shouldfail]")
{
    REQUIRE(accepted_by_schema("<cluster host=\"a\"><host>b</host></cluster>") == std::vector<std::vector<std::string>>(2));
}

TEST_CASE("an attribute and a child of different names load", "[xml]")
{
    const std::string text = "<cluster host=\"a\"><server><port>1</port></server></cluster>";
    REQUIRE(outcomes(cluster_space(), text) == std::vector<std::string>(2, "loaded cluster/host=a cluster/server/port=1"));
    REQUIRE(outcomes(sealed_space({}), text) == std::vector<std::string>(2, "loaded cluster/host=a cluster/server/port=1"));
}

TEST_CASE("duplicate non-repeated containers are refused", "[known_failing][xml][!shouldfail]")
{
    REQUIRE(accepted_by_schema("<cluster><server><port>1</port></server><server><port>2</port></server></cluster>") ==
            std::vector<std::vector<std::string>>(2));
}

TEST_CASE("every sibling of a repeated container loads", "[xml]")
{
    REQUIRE(outcomes(cluster_space(), "<cluster><node><port>1</port></node><node><port>2</port></node></cluster>") ==
            std::vector<std::string>(2, "loaded cluster/node[0]/port=1 cluster/node[1]/port=2"));
}
