#include "known_failing/load_test_support.h"
#include "known_failing/document_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

std::string verdict_on(const std::string &key, const std::string &field)
{
    const config_space space  = sealed_space({element("cluster", anchor::root()),
                                              element("server", anchor::keyspace("cluster")),
                                              primary_key_element("name", anchor::keyspace("cluster/server")),
                                              element("port", anchor::keyspace("cluster/server")),
                                              element("sub", anchor::keyspace("cluster/server")),
                                              element("name", anchor::keyspace("cluster/server/sub")),
                                              element("label", anchor::keyspace("cluster/server/sub"))});
    const std::string  other  = "<server name=\"" + key + "\">" + field + "</server>";
    const load_result  result = load_document(space, "<cluster><server name=\"web\"><port>80</port></server>" + other + "</cluster>", {.selection = "web"});
    if(result)
        return outcome(result);
    const bool named = result.error().code == errc::schema_violation && result.error().message.find("'" + key + "'") != std::string::npos;
    return named ? "refused, naming the key value" : result.error().message;
}

}

TEST_CASE("a key value that holds a separator cannot write into another instance", "[schema]")
{
    REQUIRE(verdict_on("web/sub", "<label>forged</label>") == "refused, naming the key value");
}

TEST_CASE("a key value equal to a declared child is refused and a plain one leaves the other instance alone", "[schema]")
{
    REQUIRE(verdict_on("port", "<port>81</port>") == "refused, naming the key value");
    REQUIRE(verdict_on("api", "<port>81</port>") == "loaded cluster/server/name=web cluster/server/port=80");
}
