#include "xml/empty_container_support.h"

#include "known_failing/load_test_support.h"
#include "known_failing/document_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::known_failing;
using empty_container_test::refused;

namespace {

const std::string full = "<node><host>h</host></node>";
const std::string bare = "<node><tls/></node>";

// `parent` / node[] / {host (required), tls / cert}
std::vector<schema_element> nodes_in(const std::string &parent)
{
    const anchor below_node = anchor::keyspace(parent + "/node");
    return {repeated_element("node", anchor::keyspace(parent)), required_element("host", below_node), element("tls", below_node),
            element("cert", anchor::keyspace(parent + "/node/tls"))};
}

config_space plain_nodes()
{
    std::vector<schema_element> elements = nodes_in("cluster");
    elements.insert(elements.begin(), element("cluster", anchor::root()));
    return sealed_space(elements);
}

config_space keyed_servers()
{
    std::vector<schema_element> elements{element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", anchor::keyspace("cluster/server"))};
    for(const schema_element &each : nodes_in("cluster/server"))
        elements.push_back(each);
    return sealed_space(elements);
}

xml_source cluster_of(const std::string &content)
{
    return xml_source::from(xml_source_options::of_string("<cluster>" + content + "</cluster>"));
}

std::string loaded(const config_space &space, const std::string &content, const load_options &options = {})
{
    return outcome_with_reason(load_config(space, source_stack{cluster_of(content)}, options));
}

std::string layered(const std::string &below, const std::string &above)
{
    return outcome_with_reason(load_config(plain_nodes(), source_stack{cluster_of(below), cluster_of(above)}));
}

std::string missing(const std::string &path)
{
    return refused("required field '" + path + "' is missing");
}

}

TEST_CASE("the required fields of an instance that holds only an empty container are judged", "[xml][structural][required]")
{
    CHECK(loaded(plain_nodes(), bare) == missing("cluster/node[0]/host"));
    CHECK(loaded(plain_nodes(), bare + full) == missing("cluster/node[0]/host"));
    CHECK(loaded(plain_nodes(), full + bare) == missing("cluster/node[1]/host"));
    CHECK(loaded(plain_nodes(), "<node><host>h</host><tls/></node>") == "loaded cluster/node[0]/host=h");
}

TEST_CASE("an instance of only empty containers in a later source is judged with the instance it joins", "[xml][structural][required][layer]")
{
    CHECK(layered(full, full + bare) == missing("cluster/node[1]/host"));
    CHECK(layered(full, bare) == "loaded cluster/node[0]/host=h");
    CHECK(layered(bare, full) == "loaded cluster/node[0]/host=h");
    CHECK(layered(bare, bare) == missing("cluster/node[0]/host"));
}

TEST_CASE("a required field beneath an empty container is judged in its instance", "[xml][structural][required]")
{
    const anchor       below_node = anchor::keyspace("cluster/node");
    const config_space space      = sealed_space({element("cluster", anchor::root()), repeated_element("node", anchor::keyspace("cluster")), element("host", below_node), element("tls", below_node),
                                                  required_element("cert", anchor::keyspace("cluster/node/tls"))});
    CHECK(loaded(space, bare) == missing("cluster/node[0]/tls/cert"));
}

TEST_CASE("only the selected server has the required fields of such an instance judged", "[xml][structural][required]")
{
    const std::string servers = "<server name=\"a\">" + bare + "</server><server name=\"b\">" + full + "</server>";
    CHECK(loaded(keyed_servers(), servers, {.selection = "a"}) == missing("cluster/server/node[0]/host"));
    CHECK(loaded(keyed_servers(), servers, {.selection = "b"}) == "loaded cluster/server/name=b cluster/server/node[0]/host=h");
}

TEST_CASE("a collection merged by key refuses such an instance for its missing identifier", "[xml][structural][required]")
{
    config_space_builder        builder;
    std::vector<schema_element> elements = nodes_in("cluster");
    elements.front()                     = merging(elements.front(), merge_mode::unite);
    REQUIRE(builder.register_element(element("cluster", anchor::root())));
    for(const schema_element &each : elements)
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_element(element("id", anchor::keyspace("cluster/node"))));
    REQUIRE(builder.register_identity_group(identity_group("nodes", anchor::keyspace("cluster")).members({"node"}).field("id")));

    const std::string outcome = loaded(builder_result_test::built(builder), "<node><id>a</id><host>h</host></node>" + bare);
    CAPTURE(outcome);
    CHECK(outcome.starts_with("schema_violation: "));
    CHECK(outcome.find("identifier") != std::string::npos);
    CHECK(outcome.find("required field") == std::string::npos);
}
