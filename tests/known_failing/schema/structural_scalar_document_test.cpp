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

load_result load_server(const std::string &content)
{
    const config_space space = sealed_space({element("cluster", anchor::root()),
                                             element("server", anchor::keyspace("cluster")),
                                             element("port", anchor::keyspace("cluster/server"))});
    return load_document(space, "<cluster><server>" + content + "</server></cluster>");
}

}

TEST_CASE("a scalar on a structural node in a document is refused", "[schema]")
{
    const load_result result = load_server("80");
    INFO(outcome(result));
    REQUIRE_FALSE(result);
    REQUIRE(result.error().code == errc::schema_violation);
    REQUIRE(result.error().message.find("path 'cluster/server' names a container") != std::string::npos);
}

TEST_CASE("a scalar on a leaf below the same structural node in a document loads", "[schema]")
{
    REQUIRE(outcome(load_server("<port>80</port>")) == "loaded cluster/server/port=80");
}
