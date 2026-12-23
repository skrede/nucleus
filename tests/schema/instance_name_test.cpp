#include "known_failing/load_test_support.h"

#include "nucleus/strain_scope.h"
#include "nucleus/config_space.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/argv_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/keyspace/provenance.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <sstream>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using values = std::vector<std::pair<std::string, std::string>>;

const std::string read_only  = "layering_violation: identity field 'cluster/server/name' is read-only";
const std::string unresolved = "unresolved_token: reference resolution failed for 'cluster/server/name'";
const std::string by_host    = R"(<cluster><server name="${rel:host}"><host>web</host></server></cluster>)";

std::string disagrees(const std::string &given, const std::string &instance)
{
    return "schema_violation: schema validation failed:\n  - primary-key value '" + given + "' at 'cluster/server/name' disagrees with the instance '" + instance +
            "' it is written in";
}

// cluster / {label, server (keyed by name) / {host, port}}
config_space server_space()
{
    const anchor cluster = anchor::keyspace("cluster");
    const anchor server  = anchor::keyspace("cluster/server");
    return sealed_space({element("cluster", anchor::root()), element("label", cluster), element("server", cluster), primary_key_element("name", server), element("host", server),
                         element("port", server)});
}

xml_source document(const std::string &text) { return xml_source::from(xml_source_options::of_string(text)); }

argv_source flags(const std::vector<std::string> &given) { return argv_source(given); }

runtime_source servers(values content)
{
    for(auto &[path, text] : content)
        path.insert(0, "cluster/server/");
    return runtime_source(std::move(content));
}

runtime_source key_field(const std::string &text) { return servers({{"name", text}}); }

template<typename... Sources>
std::string loaded(const load_options &options, Sources... sources)
{
    return outcome_with_reason(load_config(server_space(), source_stack(std::move(sources)...), options));
}

// With `a` selected, the key field in a layer above the instance and in one below it.
void check_in_both_orders(const values &instance, const std::string &named, const std::string &expected)
{
    CAPTURE(named);
    CHECK(loaded({.selection = "a"}, servers(instance), key_field(named)).starts_with(expected));
    CHECK(loaded({.selection = "a"}, key_field(named), servers(instance)).starts_with(expected));
}

}

// The key field has to name the selected instance, whichever of the two names is a reference (docs/api-using.md, "Keying model: primary
// key, uniqueness, strains").
TEST_CASE("a flag restates the resolved name of a server that a document names by a reference", "[schema][strain][identity]")
{
    const std::string web = "loaded cluster/server/host=web cluster/server/name=web";
    CHECK(loaded({}, document(by_host), flags({"--cluster-server-name=web"})) == web);
    CHECK(loaded({}, document(by_host), flags({"--cluster-server-name=api"})).starts_with(read_only));

    const load_result result = load_config(server_space(), source_stack(document(by_host), flags({"--cluster-server-name=web"})), {});
    REQUIRE(result);
    CHECK(result->provenance_of("cluster/server/name")->rank == 0);
}

TEST_CASE("the flags of a server that a document names by a reference replay over the document", "[schema][strain][identity]")
{
    const load_result base = load_config(server_space(), source_stack(document(by_host)), {});
    REQUIRE(base);
    const auto rendered = argv::render_document(*base);
    REQUIRE(rendered);
    std::vector<std::string> given;
    std::istringstream       lines(*rendered);
    for(std::string line; std::getline(lines, line);)
        given.push_back(line);
    CHECK(given == std::vector<std::string>{"--cluster-server-host=web", "--cluster-server-name=web"});
    CHECK(loaded({}, document(by_host), flags(given)) == outcome(base));
}

TEST_CASE("a key field that holds a reference is compared with an instance that writes its own name", "[schema][strain][identity]")
{
    check_in_both_orders({{"a/name", "a"}, {"a/host", "a"}}, "${rel:host}", "loaded cluster/server/host=a cluster/server/name=a");
    check_in_both_orders({{"a/name", "a"}, {"a/host", "a"}}, "${server.host}", "loaded cluster/server/host=a cluster/server/name=a");
    check_in_both_orders({{"a/name", "a"}, {"a/host", "b"}}, "${rel:host}", read_only);
    check_in_both_orders({{"a/name", "a"}}, "${rel:port}", unresolved);
}

TEST_CASE("a name and a key field that are both references are compared by what they resolve to", "[schema][strain][identity]")
{
    const std::string base = R"(<cluster><label>web</label><server name="${rel:host}"><host>web</host><port>1</port></server></cluster>)";
    CHECK(loaded({}, document(base), key_field("${abs:cluster/label}")) == "loaded cluster/label=web cluster/server/host=web cluster/server/name=web cluster/server/port=1");
    CHECK(loaded({}, document(base), key_field("${rel:port}")).starts_with(read_only));
}

TEST_CASE("a key that only a path gives by a reference is compared once a key field states one", "[schema][strain][identity]")
{
    const values by_reference{{"${rel:host}/host", "web"}};
    const values unresolvable{{"${rel:port}/host", "web"}};
    CHECK(loaded({}, servers(by_reference)) == "loaded cluster/server/host=web");
    CHECK(loaded({}, servers(unresolvable)) == "loaded cluster/server/host=web");
    CHECK(loaded({}, servers(by_reference), key_field("web")) == "loaded cluster/server/host=web cluster/server/name=web");
    CHECK(loaded({}, servers(by_reference), key_field("api")) == disagrees("api", "web"));
    CHECK(loaded({}, servers(unresolvable), key_field("web")).starts_with(unresolved));
}

TEST_CASE("a key field that a higher one replaces is compared too", "[schema][strain][identity]")
{
    const values port_b{{"a/port", "b"}};
    CHECK(loaded({.selection = "a"}, servers(port_b), key_field("${rel:port}"), key_field("a")) == disagrees("b", "a"));
    CHECK(loaded({.selection = "a"}, servers(port_b), key_field("${rel:host}"), key_field("a")).starts_with(unresolved));
    CHECK(loaded({.selection = "a"}, servers({{"a/host", "b"}}), key_field("${rel:host}")) == disagrees("b", "a"));
}

// Under file_level a later document gives nothing without naming the instance (docs/api-using.md, the policy table).
TEST_CASE("a key field that holds a reference and that the scope policy keeps out is not compared", "[schema][strain][identity]")
{
    const auto chained = [](strain_scope_policy scope)
    {
        load_options options{.selection = "a", .scope = scope};
        options.document_paths = {"base", "top"};
        options.make_document  = [](const std::string &path)
        { return source_handle(path == "base" ? servers({{"a/name", "a"}, {"a/host", "b"}}) : key_field("${rel:host}")); };
        return outcome_with_reason(load_config(server_space(), source_stack{}, options));
    };
    CHECK(chained(strain_scope_policy::file_level) == "loaded cluster/server/host=b cluster/server/name=a");
    CHECK(chained(strain_scope_policy::space_open_container_closed).starts_with(read_only));
}
