#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

std::string verdict_on(const std::string &key, const load_result &result)
{
    if(result)
        return outcome(result);
    const std::string &message = result.error().message;
    const bool         named   = message.find("'" + key + "'") != std::string::npos && message.find("path separator") != std::string::npos;
    return result.error().code == errc::schema_violation && named ? "refused, naming the separator" : message;
}

// The key arrives once below its own segment and once without one.
std::vector<std::string> outcomes_of(const std::string &key)
{
    const config_space       space = sealed_space({element("cluster", anchor::root()),
                                                   element("server", anchor::keyspace("cluster")),
                                                   primary_key_element("name", anchor::keyspace("cluster/server")),
                                                   element("port", anchor::keyspace("cluster/server"))});
    std::vector<std::string> outcomes;
    for(const load_result &result : {load_values(space, {{"cluster/server/a/name", key}, {"cluster/server/a/port", "1"}}, {.selection = "a"}),
                                     load_values(space, {{"cluster/server/name", key}, {"cluster/server/port", "1"}})})
        outcomes.push_back(verdict_on(key, result));
    return outcomes;
}

}

TEST_CASE("a flat key value that holds a separator is refused", "[schema]")
{
    const std::string refused = "refused, naming the separator";
    REQUIRE(outcomes_of("a/meta") == std::vector<std::string>{refused, refused});
}

TEST_CASE("a flat key value without a separator loads", "[schema]")
{
    const std::string loaded = "loaded cluster/server/name=a cluster/server/port=1";
    REQUIRE(outcomes_of("a") == std::vector<std::string>{loaded, loaded});
}
