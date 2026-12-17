#include "support/environment_test_support.h"

#include "known_failing/load_test_support.h"
#include "known_failing/document_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/projection.h"

#include "nucleus/xml/xml_source.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

const load_options select_web{.selection = "web"};

const std::string holds_a_separator = "holds the path separator '/'";
const std::string collides          = "collides with a declared element of the same name";
const std::string shaped_like_one   = "is shaped like a repeated-instance ordinal ('[n]')";

// The route and the node declare the fields of a server, so content forged into them would be recognized.
config_space servers()
{
    const anchor below_server = anchor::keyspace("cluster/server");
    return sealed_space({element("cluster", anchor::root()),
                         element("server", anchor::keyspace("cluster")),
                         primary_key_element("name", below_server),
                         element("port", below_server),
                         element("route", below_server),
                         element("name", anchor::keyspace("cluster/server/route")),
                         element("port", anchor::keyspace("cluster/server/route")),
                         repeated_element("node", below_server),
                         element("name", anchor::keyspace("cluster/server/node")),
                         element("port", anchor::keyspace("cluster/server/node"))});
}

std::string server(const std::string &key, const std::string &content)
{
    return "<server name=\"" + key + "\">" + content + "</server>";
}

load_result load_beside_web(const std::string &key)
{
    return load_document(servers(), "<cluster>" + server("web", "<port>80</port>") + server(key, "<port>81</port>") + "</cluster>", select_web);
}

load_result load_alone(const std::string &key, const std::string &port)
{
    return load_document(servers(), "<cluster>" + server(key, "<port>" + port + "</port>") + "</cluster>");
}

void check_refused(const load_result &result, errc code, const std::string &part)
{
    INFO(outcome(result));
    CHECK_FALSE(result);
    if(result)
        return;
    CAPTURE(result.error().message);
    CHECK(result.error().code == code);
    CHECK(result.error().message.find(part) != std::string::npos);
}

std::string named(const std::string &key, const std::string &reason)
{
    return "primary-key value '" + key + "' in container 'cluster/server' " + reason;
}

}

TEST_CASE("an instance key that would write into another instance is refused", "[xml][keyed]")
{
    check_refused(load_beside_web("a/b"), errc::schema_violation, named("a/b", holds_a_separator));
    check_refused(load_beside_web("route"), errc::schema_violation, named("route", collides));
    check_refused(load_beside_web("node[0]"), errc::schema_violation, named("node[0]", collides));
    check_refused(load_beside_web("node"), errc::schema_violation, named("node", collides));
    check_refused(load_beside_web("x[0]"), errc::schema_violation, named("x[0]", shaped_like_one));
}

TEST_CASE("an empty or malformed instance key is still a malformed document", "[xml][keyed]")
{
    check_refused(load_beside_web(""), errc::malformed_source, "explicit empty primary-key value in container 'cluster/server': an empty primary-key value is not a valid identity");
    check_refused(load_beside_web("x[y]"), errc::malformed_source, "malformed indexed segment 'x[y]'");
}

TEST_CASE("an instance key that only resembles a declared child loads", "[xml][keyed]")
{
    const std::string loaded = "loaded cluster/server/name=web cluster/server/port=80";
    CHECK(outcome(load_beside_web("webport")) == loaded);
    CHECK(outcome(load_beside_web("route2")) == loaded);
}

TEST_CASE("a key written as a child element is held to the same rule", "[xml][keyed]")
{
    check_refused(load_document(servers(), "<cluster><server><name>a/b</name><port>80</port></server></cluster>"), errc::schema_violation, named("a/b", holds_a_separator));
}

TEST_CASE("the reader itself refuses a bad instance key", "[xml][keyed]")
{
    schema_projection projection;
    projection.set_key("cluster/server", "name");
    xml_source source = xml_source::from(xml_source_options::of_string("<cluster>" + server("a/b", "<port>80</port>") + "</cluster>"));
    source.apply_projection(projection);
    const config_source_result pulled = source.pull();
    REQUIRE_FALSE(pulled);
    CHECK(pulled.error().code == errc::schema_violation);
    CHECK(pulled.error().message == named("a/b", holds_a_separator));
}

TEST_CASE("an instance key is read as it is written, tokens included", "[xml][keyed]")
{
    check_refused(load_alone("${rel:route/port}", "80"), errc::schema_violation, named("${rel:route/port}", holds_a_separator));
    environment_test::set_variable("NUCLEUS_TEST_INSTANCE", "web");
    CHECK(outcome(load_alone("${env.NUCLEUS_TEST_INSTANCE}", "80")) == "loaded cluster/server/name=web cluster/server/port=80");
    environment_test::set_variable("NUCLEUS_TEST_INSTANCE", "/srv/web");
    check_refused(load_alone("${env.NUCLEUS_TEST_INSTANCE}", "80"), errc::schema_violation, named("/srv/web", holds_a_separator));
}

TEST_CASE("an instance key that holds a reference is judged by what it resolves to", "[xml][keyed]")
{
    CHECK(outcome(load_alone("${rel:port}", "ab")) == "loaded cluster/server/name=ab cluster/server/port=ab");
    check_refused(load_alone("${rel:port}", "a/b"), errc::schema_violation, named("a/b", holds_a_separator));
    check_refused(load_alone("${rel:port}", "route"), errc::schema_violation, named("route", collides));
}
