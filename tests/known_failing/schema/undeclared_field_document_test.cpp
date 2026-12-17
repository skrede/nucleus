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

load_result load_servers(const std::string &document, const load_options &options = {})
{
    const config_space space = sealed_space({element("cluster", anchor::root()),
                                             element("server", anchor::keyspace("cluster")),
                                             primary_key_element("name", anchor::keyspace("cluster/server")),
                                             element("port", anchor::keyspace("cluster/server"))});
    return load_document(space, document, options);
}

std::string server_with(const std::string &field)
{
    return "<cluster><server><name>a</name>" + field + "</server></cluster>";
}

}

TEST_CASE("an undeclared field of a keyed instance in a document is refused", "[known_failing][schema][!shouldfail]")
{
    const load_result result = load_servers(server_with("<prot>80</prot><port>1</port>"), {.selection = "a"});
    REQUIRE(verdict_on_misspelled("prot", result) == "refused, naming prot");
}

TEST_CASE("a declared field of a keyed instance in a document loads and a misspelled container is refused", "[schema]")
{
    const load_result declared   = load_servers(server_with("<port>1</port>"), {.selection = "a"});
    const load_result misspelled = load_servers("<cluster><servr><port>80</port></servr></cluster>");
    REQUIRE(outcome(declared) == "loaded cluster/server/name=a cluster/server/port=1");
    REQUIRE(verdict_on_misspelled("servr", misspelled) == "refused, naming servr");
}
