#include "known_failing/load_test_support.h"
#include "known_failing/document_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

const std::string unparsable = "<cluster><server></cluster>";

config_space servers()
{
    const anchor below_server = anchor::keyspace("cluster/server");
    return sealed_space({element("cluster", anchor::root()),
                         element("server", anchor::keyspace("cluster")),
                         primary_key_element("name", below_server),
                         element("port", below_server),
                         repeated_element("node", below_server),
                         element("port", anchor::keyspace("cluster/server/node"))});
}

load_result load_below(const std::string &path, const std::string &document)
{
    return load_config(servers(), source_stack{runtime_source({{path, "1"}}), xml_source::from(xml_source_options::of_string(document))});
}

void check_refused(const load_result &result, errc code, const std::string &named, const std::string &hidden = {})
{
    INFO(outcome(result));
    REQUIRE_FALSE(result);
    CHECK(result.error().code == code);
    CAPTURE(result.error().message);
    CHECK(result.error().message.find(named) != std::string::npos);
    if(!hidden.empty())
        CHECK(result.error().message.find(hidden) == std::string::npos);
}

}

TEST_CASE("an undeclared path is reported before the error of a later source", "[xml][admission]")
{
    check_refused(load_below("cluster/serverr", "<cluster><server name='port'/></cluster>"), errc::schema_violation, "path 'cluster/serverr' is not declared");
    check_refused(load_below("cluster/server/prot", unparsable), errc::schema_violation, "path 'cluster/server/prot' is not declared");
    check_refused(load_below("cluster/serverr", "<cluster><server name='a'><node extend='wide'><port>1</port></node></server></cluster>"),
                  errc::schema_violation, "path 'cluster/serverr' is not declared");
}

TEST_CASE("the error of a later source stands when no path is at fault", "[xml][admission]")
{
    check_refused(load_below("cluster/server/port", unparsable), errc::malformed_source, "source 'stack[1]'");
    check_refused(load_below("cluster/server/port", "<cluster><server name='port'/></cluster>"), errc::schema_violation, "primary-key value 'port'");
    check_refused(load_below("cluster/server/port", "<cluster><server name='a'><node extend='wide'><port>1</port></node></server></cluster>"),
                  errc::layering_violation, "'cluster/server/node'");
}

TEST_CASE("a document reports its first bad primary key alone", "[xml][admission]")
{
    check_refused(load_document(servers(), "<cluster><server name='port'/><server name='a/b'/></cluster>"), errc::schema_violation, "primary-key value 'port'", "'a/b'");
}

TEST_CASE("a document that cannot be read is reported alone", "[xml][admission]")
{
    load_options options;
    options.document_paths = {"first.xml", "second.xml"};
    options.make_document  = [](const std::string &path) -> source_handle
    {
        const std::string text = path.ends_with("first.xml") ? "<cluster><serverr/></cluster>" : unparsable;
        return source_handle(xml_source::from(xml_source_options::of_string(text)));
    };
    check_refused(load_config(servers(), source_stack{}, options), errc::malformed_source, "second.xml", "serverr");
}

TEST_CASE("an ordinal above a document that names its instances by key is refused", "[xml][admission]")
{
    check_refused(load_config(servers(), source_stack{xml_source::from(xml_source_options::of_string("<cluster><server name='a'/></cluster>")), runtime_source({{"cluster/server[0]/port", "1"}})}),
                  errc::schema_violation, "path 'cluster/server[0]/port' names an instance of 'cluster/server' by ordinal, and 'cluster/server/a/name' names one by its key");
}
