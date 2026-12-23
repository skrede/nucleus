#include "known_failing/load_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

// cluster / server (keyed by name) / {host, user (unique), auth / token, route[] / port}
config_space server_space()
{
    const anchor server = anchor::keyspace("cluster/server");
    return sealed_space({element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server), element("host", server),
                         unique_element("user", server), element("auth", server), element("token", anchor::keyspace("cluster/server/auth")), repeated_element("route", server),
                         element("port", anchor::keyspace("cluster/server/route"))});
}

// The documents form one chain, base first.
load_result load_chain(const std::vector<std::string> &documents, const std::string &selected)
{
    load_options options;
    options.selection = selected;
    for(std::size_t i = 0; i < documents.size(); ++i)
        options.document_paths.push_back(std::to_string(i));
    options.make_document = [&documents](const std::string &path)
    { return source_handle(xml_source::from(xml_source_options::of_string("<cluster>" + documents[std::stoul(path)] + "</cluster>"))); };
    return load_config(server_space(), source_stack{}, options);
}

// Two servers must not load one value (docs/api-using.md, "Keying model: primary key, uniqueness, strains"): `b` loads the text, so a
// server `a` that states it is refused, whichever of the two is selected.
void check_compared_as(std::vector<std::string> documents, const std::string &text)
{
    const load_result alone = load_chain(documents, "b");
    REQUIRE(alone);
    CHECK(alone->get("cluster/server/user").value_or("no user") == text);
    documents.front().insert(0, "<server name=\"a\"><user>" + text + "</user></server>");
    for(const std::string selected : {"a", "b"})
        CHECK(outcome_with_reason(load_chain(documents, selected)) ==
              "layering_violation: unique field 'user' in container 'cluster/server' has duplicate value '" + text + "' across instances: 'a', 'b'");
}

}

TEST_CASE("a unique value that a wide re-opening admits is compared", "[schema][unique][reopen]")
{
    check_compared_as({"<server name=\"b\"><user>2</user></server>", "<server name=\"b\" extend=\"wide\"><user>1</user></server>"}, "1");
    check_compared_as({"<server name=\"b\"><user>2</user></server>", "<server name=\"b\" extend=\"narrow\"><user>1</user></server>"}, "2");
}

TEST_CASE("a unique field reads the route of its server and not the one that the document lets it inherit", "[schema][unique][inheritance]")
{
    check_compared_as({"<server><route><port>2</port></route></server><server name=\"b\"><user>${rel:route[0]/port}</user><route><port>3</port></route></server>"}, "3");
}

TEST_CASE("a unique field finds no value in an empty container", "[schema][unique][empty_container]")
{
    check_compared_as({"<server name=\"b\"><user>${rel:auth ?? none}</user><auth/></server>"}, "none");
}

TEST_CASE("a unique field reads an inherited field through the tokenizer of the key", "[schema][unique][inheritance]")
{
    check_compared_as({"<server><host>h</host></server><server name=\"b\"><user>${server.host}</user></server>"}, "h");
}
