#include "known_failing/load_test_support.h"
#include "known_failing/document_test_support.h"

#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/xml/xml_source.h"
#include "nucleus/xml/xml_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

config_space two_root_space()
{
    return sealed_space({element("server", anchor::root()), element("port", anchor::keyspace("server")),
                         element("node", anchor::root()), element("host", anchor::keyspace("node"))});
}

config config_of(std::map<std::string, std::string> values)
{
    auto made = config::from_values(std::move(values));
    REQUIRE(made);
    return std::move(made).value();
}

// The artifact of the emitter that knows the schema, then that of the one that does not.
std::vector<std::string> rendered_two_roots(const std::string &space_name)
{
    const config two_roots = config_of({{"server/port", "80"}, {"node/host", "a"}});
    return {xml::render_document(two_roots, two_root_space(), space_name).value_or("refused"),
            xml::render_document_schema_blind(two_roots, space_name).value_or("refused")};
}

std::string reloaded(const std::string &artifact, const std::string &space_name)
{
    xml_source document = xml_source::from(xml_source_options::of_string(artifact));
    document.with_space_name(space_name);
    return outcome(load_config(two_root_space(), source_stack{std::move(document)}));
}

std::string rendered_blind(std::map<std::string, std::string> values)
{
    return xml::render_document_schema_blind(config_of(std::move(values))).value_or("refused");
}

}

TEST_CASE("a configuration with several root keys and no space name is not emitted", "[known_failing][emit][!shouldfail]")
{
    REQUIRE(rendered_two_roots("") == std::vector<std::string>{"refused", "refused"});
}

TEST_CASE("a configuration with several root keys round-trips under a space name", "[emit]")
{
    for(const std::string &artifact : rendered_two_roots("cluster"))
        REQUIRE(reloaded(artifact, "cluster") == "loaded node/host=a server/port=80");
}

TEST_CASE("a document of mixed content is not emitted without a schema", "[known_failing][emit][!shouldfail]")
{
    REQUIRE(rendered_blind({{"server", "a"}, {"server/port", "80"}}) == "refused");
}

TEST_CASE("the reader and the emitter that knows the schema refuse mixed content", "[emit]")
{
    const config mixed = config_of({{"server", "a"}, {"server/port", "80"}});
    REQUIRE_FALSE(xml::render_document(mixed, two_root_space()));
    REQUIRE(outcome(load_document(two_root_space(), "<server>a<port>80</port></server>")) == "malformed_source");
    REQUIRE(reloaded(rendered_blind({{"server/port", "80"}}), "") == "loaded server/port=80");
}
