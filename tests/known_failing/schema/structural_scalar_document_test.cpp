#include "known_failing/load_test_support.h"
#include "known_failing/document_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

std::string outcome_of(const std::string &content)
{
    const config_space space  = sealed_space({element("cluster", anchor::root()),
                                              element("server", anchor::keyspace("cluster")),
                                              element("port", anchor::keyspace("cluster/server"))});
    const load_result  result = load_document(space, "<cluster><server>" + content + "</server></cluster>");
    return result ? outcome(result) : "refused";
}

}

TEST_CASE("a scalar on a structural node in a document is refused", "[known_failing][schema][!shouldfail]")
{
    REQUIRE(outcome_of("80") == "refused");
}

TEST_CASE("a scalar on a leaf below the same structural node in a document loads", "[schema]")
{
    REQUIRE(outcome_of("<port>80</port>") == "loaded cluster/server/port=80");
}
