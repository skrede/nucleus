#include "xml/empty_container_support.h"

#include "known_failing/load_test_support.h"

#include "nucleus/config_space.h"
#include "nucleus/strain_scope.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <array>
#include <string>
#include <vector>
#include <cstddef>

using namespace nucleus;
using namespace nucleus::known_failing;
using namespace nucleus::empty_container_test;

namespace {

constexpr std::array<strain_scope_policy, 3> policies{strain_scope_policy::file_level, strain_scope_policy::space_open_container_closed,
                                                      strain_scope_policy::container_open_until_next_strain};

const std::string ca_c = "loaded cluster/server/h=1 cluster/server/name=a cluster/server/tls/ca=c";
const std::string ca_d = "loaded cluster/server/h=1 cluster/server/name=a cluster/server/tls/ca=d";

config_space plain_servers()
{
    const anchor         server = anchor::keyspace("cluster/server");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server),
                                      element("h", server), element("tls", server), element("ca", anchor::keyspace("cluster/server/tls"))})
        REQUIRE(builder.register_element(each));
    return builder_result_test::built(builder);
}

std::string extending(const std::string &base, const std::string &extend, const std::string &content)
{
    return "<cluster inherit=\"" + base + "\"><server name=\"a\" extend=\"" + extend + "\">" + content + "</server></cluster>";
}

source_handle document(const std::string &text)
{
    return source_handle(xml_source::from(xml_source_options::of_string(text)));
}

load_result load_stack(const config_space &space, const std::vector<std::string> &documents)
{
    source_stack stack;
    for(const std::string &text : documents)
        stack.push_back(document(text));
    return load_config(space, stack, {.selection = "a", .scope = strain_scope_policy::container_open_until_next_strain});
}

// A document of the chain is named d<position>.xml, and the last one is loaded.
load_result load_chain(const config_space &space, const std::vector<std::string> &documents, strain_scope_policy scope)
{
    std::map<std::string, std::string> named;
    for(std::size_t at = 0; at < documents.size(); ++at)
        named["d" + std::to_string(at) + ".xml"] = documents[at];
    load_options options{.selection = "a", .scope = scope};
    options.document_paths = {"d" + std::to_string(documents.size() - 1) + ".xml"};
    options.make_document  = [named](const std::string &path)
    { return document(named.at(path)); };
    source_stack stack;
    return load_config(space, stack, options);
}

}

TEST_CASE("an admitted empty element hides nothing an excluded source displaced beneath it", "[xml][structural][scope]")
{
    const config_space                          space     = plain_servers();
    const std::string                           ca        = in_server("<tls><ca>c</ca></tls>", "a");
    const std::string                           empty     = in_server("<tls/>", "a");
    const std::string                           displaces = "<cluster><server name=\"b\"><h>2</h></server><server name=\"a\"><tls><ca>d</ca></tls></server></cluster>";
    const std::vector<std::vector<std::string>> stacks{{ca, empty, empty, displaces}, {ca, empty, displaces}};
    for(const std::vector<std::string> &documents : stacks)
    {
        CAPTURE(documents);
        CHECK(outcome_with_reason(load_stack(space, documents)) == "loaded cluster/server/name=a cluster/server/tls/ca=c");
    }
}

TEST_CASE("an inherit chain keeps what an empty element on a plain container covers", "[xml][structural][scope]")
{
    const config_space                          space  = plain_servers();
    const std::string                           base   = in_server("<tls><ca>c</ca></tls><h>1</h>", "a");
    const std::string                           narrow = extending("d0.xml", "narrow", "<tls><ca>d</ca></tls>");
    const std::vector<std::vector<std::string>> chains{{base, narrow, extending("d1.xml", "narrow", "<tls/>"), extending("d2.xml", "wide", "<tls/>")},
                                                       {base, narrow, extending("d1.xml", "wide", "<tls/>")}};
    const std::array<std::string, 3>            verdicts{ca_c, ca_c, ca_d};
    for(const std::vector<std::string> &documents : chains)
        for(std::size_t at = 0; at < policies.size(); ++at)
        {
            CAPTURE(documents, policies[at]);
            CHECK(outcome_with_reason(load_chain(space, documents, policies[at])) == verdicts[at]);
        }
}
