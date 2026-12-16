#include "known_failing/load_test_support.h"
#include "known_failing/document_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

std::string outcome_of(const std::string &servers, const load_options &options)
{
    const config_space space  = sealed_space({element("cluster", anchor::root()),
                                              element("server", anchor::keyspace("cluster")),
                                              primary_key_element("name", anchor::keyspace("cluster/server")),
                                              element("port", anchor::keyspace("cluster/server")),
                                              repeated_element("route", anchor::keyspace("cluster/server")),
                                              element("port", anchor::keyspace("cluster/server/route"))});
    const load_result  result = load_document(space, "<cluster>" + servers + "</cluster>", options);
    return result ? outcome(result) : result.error().message;
}

// One server with two routes, then a named server beside one that only supplies a route.
std::vector<std::string> outcomes_with(const std::string &attribute)
{
    return {outcome_of("<server" + attribute + "><route><port>1</port></route><route><port>2</port></route></server>", {}),
            outcome_of("<server name=\"a\"><port>1</port></server><server" + attribute + "><route><port>2</port></route></server>", {.selection = "a"})};
}

}

TEST_CASE("an anonymous keyed instance keeps its repeated containers", "[known_failing][schema][!shouldfail]")
{
    REQUIRE(outcomes_with("") ==
            std::vector<std::string>{"loaded cluster/server/route[0]/port=1 cluster/server/route[1]/port=2",
                                     "loaded cluster/server/name=a cluster/server/port=1 cluster/server/route[0]/port=2"});
}

TEST_CASE("a named keyed instance keeps its repeated containers", "[schema]")
{
    REQUIRE(outcomes_with(" name=\"b\"") ==
            std::vector<std::string>{"loaded cluster/server/name=b cluster/server/route[0]/port=1 cluster/server/route[1]/port=2",
                                     "loaded cluster/server/name=a cluster/server/port=1"});
}
