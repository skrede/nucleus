#include "known_failing/load_test_support.h"
#include "known_failing/document_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/xml/xml_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

// docs/api-implementations.md, the XML source: these two attributes are its grammar, not content.
std::vector<std::string> directive_names()
{
    return {"inherit", "extend"};
}

expected<config_space, error> space_keyed_by(const std::string &key)
{
    const anchor         server = anchor::keyspace("cluster/server");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")),
                                      primary_key_element(key, server), element("port", server)})
        if(const registration_result added = builder.register_element(each); !added)
            return nucleus::unexpected(added.error());
    return builder.build();
}

load_result load_server(const config_space &space, const std::string &key)
{
    return load_document(space, "<cluster><server><" + key + ">a</" + key + "><port>80</port></server></cluster>");
}

std::string loaded_server(const std::string &key)
{
    return "loaded cluster/server/" + key + "=a cluster/server/port=80";
}

std::string what_reads_back(const std::string &key)
{
    const expected<config_space, error> space = space_keyed_by(key);
    if(!space)
        return "refused";
    const load_result loaded = load_server(*space, key);
    if(!loaded)
        return "nothing was emitted, " + loaded.error().message;
    const expected<std::string, error> artifact = xml::render_document(*loaded, *space);
    if(!artifact)
        return "refused";
    const load_result reloaded = load_document(*space, *artifact);
    return reloaded ? outcome(reloaded) : reloaded.error().message;
}

}

// docs/api-using.md: "reloading with the same sealed schema and format settings preserves the exact concrete key set and
// stored strings". A refusal at registration, at build or at emit leaves no document to reload, so it passes as well.
TEST_CASE("a primary key named like a document directive never yields a document that reads back differently", "[known_failing][emit][!shouldfail]")
{
    std::vector<std::string> misread;
    for(const std::string &key : directive_names())
        if(const std::string read = what_reads_back(key); read != "refused" && read != loaded_server(key))
            misread.push_back(key + ": " + read);
    REQUIRE(misread == std::vector<std::string>{});
}

TEST_CASE("a primary key with an ordinary name round-trips", "[emit]")
{
    REQUIRE(what_reads_back("name") == loaded_server("name"));
}

TEST_CASE("a primary key named like a document directive loads wherever its schema builds", "[emit]")
{
    for(const std::string &key : directive_names())
        if(const expected<config_space, error> space = space_keyed_by(key); space)
            CHECK(outcome(load_server(*space, key)) == loaded_server(key));
}
