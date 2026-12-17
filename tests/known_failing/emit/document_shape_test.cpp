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

config_space several_roots_space()
{
    return sealed_space({element("server", anchor::root()), element("port", anchor::keyspace("server")),
                         element("node", anchor::root()), element("host", anchor::keyspace("node")),
                         repeated_element("route", anchor::root()), element("via", anchor::keyspace("route"))});
}

config config_of(std::map<std::string, std::string> values)
{
    auto made = config::from_values(std::move(values));
    REQUIRE(made);
    return std::move(made).value();
}

// Two keys at the root, then two instances of one key. For each, the artifact of the emitter that knows the schema comes
// before that of the one that does not.
std::vector<std::string> rendered_roots(const std::string &space_name)
{
    std::vector<std::string> artifacts;
    for(const config &several : {config_of({{"server/port", "80"}, {"node/host", "a"}}),
                                 config_of({{"route[0]/via", "a"}, {"route[1]/via", "b"}})})
    {
        artifacts.push_back(xml::render_document(several, several_roots_space(), space_name).value_or("refused"));
        artifacts.push_back(xml::render_document_schema_blind(several, space_name).value_or("refused"));
    }
    return artifacts;
}

std::string reloaded(const std::string &artifact, const std::string &space_name)
{
    xml_source document = xml_source::from(xml_source_options::of_string(artifact));
    document.with_space_name(space_name);
    return outcome(load_config(several_roots_space(), source_stack{std::move(document)}));
}

std::string rendered_blind(std::map<std::string, std::string> values)
{
    return xml::render_document_schema_blind(config_of(std::move(values))).value_or("refused");
}

}

TEST_CASE("a configuration with several root elements and no space name is not emitted", "[known_failing][emit][!shouldfail]")
{
    REQUIRE(rendered_roots("") == std::vector<std::string>(4, "refused"));
}

TEST_CASE("a configuration with several root elements round-trips under a space name", "[emit]")
{
    std::vector<std::string> outcomes;
    for(const std::string &artifact : rendered_roots("cluster"))
        outcomes.push_back(reloaded(artifact, "cluster"));
    const std::string keys      = "loaded node/host=a server/port=80";
    const std::string instances = "loaded route[0]/via=a route[1]/via=b";
    REQUIRE(outcomes == std::vector<std::string>{keys, keys, instances, instances});
}

TEST_CASE("a document of mixed content is not emitted without a schema", "[known_failing][emit][!shouldfail]")
{
    REQUIRE(rendered_blind({{"server", "a"}, {"server/port", "80"}}) == "refused");
}

TEST_CASE("the reader and the emitter that knows the schema refuse mixed content", "[emit]")
{
    const config mixed = config_of({{"server", "a"}, {"server/port", "80"}});
    REQUIRE_FALSE(xml::render_document(mixed, several_roots_space()));
    REQUIRE(outcome(load_document(several_roots_space(), "<server>a<port>80</port></server>")) == "malformed_source");
    REQUIRE(reloaded(rendered_blind({{"server/port", "80"}}), "") == "loaded server/port=80");
}
