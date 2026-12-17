#include "support/builder_result_test_support.h"

#include "nucleus/config_space.h"
#include "nucleus/strain_scope.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;

namespace {

config_space output_space()
{
    const anchor         server = anchor::keyspace("cluster/server");
    const anchor         output = anchor::keyspace("cluster/server/output");
    config_space_builder builder;
    for(const schema_element &element : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server),
                                         element("port", server), merging(repeated_element("output", server), merge_mode::replace_by_key),
                                         element("id", output), element("path", output)})
        REQUIRE(builder.register_element(element));
    REQUIRE(builder.register_identity_group(identity_group("outputs", server).members({"output"}).field("id")));
    return builder_result_test::built(builder);
}

source_handle server_document(const std::string &path)
{
    const bool        base = path == "base.xml";
    const std::string text = std::string("<cluster><server name=\"primary\"") + (base ? ">" : " extend=\"narrow\">") +
            "<port>" + (base ? "1" : "2") + "</port>" +
            "<output><id>o</id><path>" + (base ? "/base" : "/top") + "</path></output></server></cluster>";
    return source_handle(xml_source::from(xml_source_options::of_string(text)));
}

// The value at a path after the second document reopened the strain that the first one defines.
std::string reopened(strain_scope_policy scope, const std::string &path)
{
    load_options options;
    options.scope          = scope;
    options.document_paths = {"base.xml", "top.xml"};
    options.make_document  = server_document;
    source_stack      stack;
    const load_result result = load_config(output_space(), stack, options);
    return result ? result->get(path).value_or("absent") : result.error().message;
}

std::vector<std::string> under_freezing_policies(const std::string &path)
{
    return {reopened(strain_scope_policy::space_open_container_closed, path), reopened(strain_scope_policy::file_level, path)};
}

}

// Both policies freeze the strain at the layer that defines it (docs/api-using.md, the table of scope policies).
TEST_CASE("a keyed collection obeys the strain scope policy", "[known_failing][strain][!shouldfail]")
{
    REQUIRE(under_freezing_policies("cluster/server/output[0]/path") == std::vector<std::string>{"/base", "/base"});
}

TEST_CASE("a plain leaf of a strain obeys the strain scope policy", "[strain]")
{
    REQUIRE(under_freezing_policies("cluster/server/port") == std::vector<std::string>{"1", "1"});
}

TEST_CASE("an open strain takes the keyed collection and the plain leaf of the reopening document", "[strain]")
{
    REQUIRE(reopened(strain_scope_policy::container_open_until_next_strain, "cluster/server/output[0]/path") == "/top");
    REQUIRE(reopened(strain_scope_policy::container_open_until_next_strain, "cluster/server/port") == "2");
}
