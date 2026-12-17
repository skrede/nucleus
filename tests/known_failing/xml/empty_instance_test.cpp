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

const load_options selected_server{.selection = "a"};

config_space cluster_space()
{
    return sealed_space({element("cluster", anchor::root()),
                         repeated_element("tag", anchor::keyspace("cluster")),
                         repeated_element("node", anchor::keyspace("cluster")),
                         element("port", anchor::keyspace("cluster/node")),
                         element("server", anchor::keyspace("cluster")),
                         primary_key_element("name", anchor::keyspace("cluster/server")),
                         repeated_element("route", anchor::keyspace("cluster/server")),
                         element("port", anchor::keyspace("cluster/server/route"))});
}

std::string in_cluster(const std::string &content)
{
    return "<cluster>" + content + "</cluster>";
}

std::string in_server(const std::string &content)
{
    return in_cluster("<server name=\"a\">" + content + "</server>");
}

}

TEST_CASE("an empty repeated instance is refused at load", "[known_failing][xml][!shouldfail]")
{
    REQUIRE(accepted(cluster_space(), {in_cluster("<node/><node><port>1</port></node>"), in_cluster("<node><port>1</port></node><node/>")}) ==
            std::vector<std::string>{});
}

TEST_CASE("an empty repeated leaf and an instance with an empty child load as empty strings", "[xml]")
{
    REQUIRE(outcomes(cluster_space(), in_cluster("<tag/><tag>b</tag>")) == std::vector<std::string>(2, "loaded cluster/tag[0]= cluster/tag[1]=b"));
    REQUIRE(outcomes(cluster_space(), in_cluster("<node><port/></node><node><port>1</port></node>")) ==
            std::vector<std::string>(2, "loaded cluster/node[0]/port= cluster/node[1]/port=1"));
}

TEST_CASE("an empty repeated instance in a selected strain is refused", "[known_failing][xml][!shouldfail]")
{
    REQUIRE(accepted(cluster_space(), {in_server("<route/><route><port>1</port></route>"), in_server("<route><port>1</port></route><route/>")},
                     selected_server) == std::vector<std::string>{});
}

TEST_CASE("an instance with an empty child in a selected strain loads", "[xml]")
{
    REQUIRE(outcomes(cluster_space(), in_server("<route><port/></route><route><port>1</port></route>"), selected_server) ==
            std::vector<std::string>(2, "loaded cluster/server/name=a cluster/server/route[0]/port= cluster/server/route[1]/port=1"));
}
