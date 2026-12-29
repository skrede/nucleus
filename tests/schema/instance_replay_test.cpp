#include "known_failing/load_test_support.h"

#include "nucleus/strain_scope.h"
#include "nucleus/config_space.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/argv_emitter.h"
#include "nucleus/argv/multispace_argv_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/cli_flag.h"

#include "nucleus/keyspace/key_path.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <sstream>
#include <utility>
#include <algorithm>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using values = std::vector<std::pair<std::string, std::string>>;
using flags  = std::vector<std::string>;

const values two_servers{{"a/host", "ha"}, {"a/user", "ua"}, {"b/user", "ub"}};

// cluster / server (keyed by name) / {host, user (unique), tag[], node[] / {port, tag[]}}
const config_space &server_space()
{
    static const config_space space = []
    {
        const anchor server = anchor::keyspace("cluster/server");
        return sealed_space({element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server),
                             element("host", server), unique_element("user", server), repeated_element("node", server), element("port", anchor::keyspace("cluster/server/node")),
                             repeated_element("tag", server), repeated_element("tag", anchor::keyspace("cluster/server/node"))});
    }();
    return space;
}

source_handle servers(values content)
{
    for(auto &[path, text] : content)
        path.insert(0, path.starts_with('[') ? "cluster/server" : "cluster/server/");
    return source_handle(runtime_source(std::move(content)));
}

load_result loaded(const values &base, const load_options &options = {}) { return load_config(server_space(), source_stack(servers(base)), options); }

flags rendered(const load_result &result, const argv::emitter &form = {})
{
    REQUIRE(result);
    const auto text = form.render_document(*result, server_space());
    REQUIRE(text);
    flags              given;
    std::istringstream lines(*text);
    for(std::string line; std::getline(lines, line);)
        given.push_back(line);
    return given;
}

template<typename Source>
source_handle addressed(Source source, const argv::emitter &form)
{
    source.recognize_with(recognizer_of(server_space()));
    source.delimit_with(form.delimiter);
    source.anchor_at(form.anchor);
    return source_handle(std::move(source));
}

source_handle flag_layer(const flags &given, const argv::emitter &form)
{
    if(form.space_name.empty())
        return addressed(argv_source(given), form);
    multispace_argv_source source(given);
    source.register_space(form.space_name);
    auto view = source.for_space(form.space_name);
    REQUIRE(view);
    return addressed(std::move(view).value(), form);
}

std::string replayed(source_handle base, const flags &given, const load_options &options, const argv::emitter &form = {})
{
    return outcome_with_reason(load_config(server_space(), source_stack(std::move(base), flag_layer(given, form)), options));
}

void check_replay(const values &base, const std::string &selected, const std::string &expected)
{
    const load_options options{.selection = selected};
    CHECK(replayed(servers(base), rendered(loaded(base, options)), options) == expected);
}

// Every order and either reader has to give the same, so one text stands for all of them.
std::string replayed_in_any_order(const values &base, flags given, const argv::emitter &form = {})
{
    const std::string ordered = replayed(servers(base), given, {}, form);
    argv_source       blind(given);
    blind.delimit_with(form.delimiter).anchor_at(form.anchor);
    const auto unrecognized = load_config(server_space(), source_stack(servers(base), source_handle(std::move(blind))));
    CHECK(outcome_with_reason(unrecognized) == ordered);
    std::ranges::reverse(given);
    CHECK(replayed(servers(base), given, {}, form) == ordered);
    return ordered;
}

argv::emitter anchored(const std::string &path) { return {{}, key_path::parse(path).value(), {}}; }

}

// docs/cli-grammar.md, "Flat replay and repeated anchors".
TEST_CASE("the flags of a server that only its path names replay over the base", "[schema][strain][replay]")
{
    const flags given = rendered(loaded(two_servers, {.selection = "a"}));
    CHECK(given == flags{"--cluster-server-host=ha", "--cluster-server-name=a", "--cluster-server-user=ua"});
    for(const strain_scope_policy scope : {strain_scope_policy::file_level, strain_scope_policy::space_open_container_closed, strain_scope_policy::container_open_until_next_strain})
        CHECK(replayed(servers(two_servers), given, {.selection = "a", .scope = scope}) == "loaded cluster/server/host=ha cluster/server/name=a cluster/server/user=ua");
    CHECK(replayed(servers(two_servers), given, {.selection = "b"}).starts_with("layering_violation: identity field 'cluster/server/name' is read-only"));
}

TEST_CASE("the flags of a server that derives its unique field from its nodes replay over the base", "[schema][strain][replay]")
{
    const std::string port = "${rel:node[0]/port}";
    const values      base{{"a/node[0]/port", "1"}, {"a/user", port}, {"b/node[0]/port", "2"}, {"b/user", port}};
    check_replay(base, "a", "loaded cluster/server/name=a cluster/server/node[0]/port=1 cluster/server/user=1");
    check_replay(base, "b", "loaded cluster/server/name=b cluster/server/node[0]/port=2 cluster/server/user=2");
}

TEST_CASE("the key flag follows the anchor, the delimiter and the space name of the emitter", "[schema][strain][replay]")
{
    const load_options                                       options{.selection = "a"};
    const std::vector<std::pair<argv::emitter, std::string>> forms{{anchored("cluster/server"), "--name=a"},
                                                                   {anchored("cluster"), "--server-name=a"},
                                                                   {{cli_delimiter::parse("::").value(), {}, {}}, "--cluster::server::name=a"},
                                                                   {{{}, {}, "alpha"}, "--alpha-cluster-server-name=a"}};
    for(const auto &[form, key] : forms)
    {
        const load_result result = loaded(two_servers, options);
        const flags       given  = rendered(result, form);
        REQUIRE(given.size() == 3);
        CHECK(given[1] == key);
        CHECK(replayed(servers(two_servers), given, options, form) == "loaded cluster/server/host=ha cluster/server/name=a cluster/server/user=ua");
    }
}

TEST_CASE("a server that is named by a reference gives its resolved name", "[schema][strain][replay][xml]")
{
    const auto document = []
    { return source_handle(xml_source::from(xml_source_options::of_string(
              R"(<cluster><server name="${rel:host}"><host>web</host><user>u</user></server><server name="b"><user>ub</user></server></cluster>)"))); };
    const load_options options{.selection = "${rel:host}"};
    const std::string  web = "loaded cluster/server/host=web cluster/server/name=web cluster/server/user=u";
    const values       path{{"${rel:host}/host", "web"}, {"${rel:host}/user", "u"}, {"b/user", "ub"}};
    const flags        expected{"--cluster-server-host=web", "--cluster-server-name=web", "--cluster-server-user=u"};
    CHECK(rendered(load_config(server_space(), source_stack(document()), options)) == expected);
    CHECK(replayed(document(), expected, options) == web);
    CHECK(rendered(loaded(path, options)) == expected);
    CHECK(replayed(servers(path), expected, options) == web);
}

TEST_CASE("the flags of servers named by ordinal replay over a base with other values", "[schema][strain][replay]")
{
    const values      base{{"[0]/host", "old"}, {"[0]/node[0]/port", "old"}, {"[0]/node[1]/port", "old"}, {"[0]/node[1]/tag[0]", "old"}, {"[0]/tag[0]", "old"}, {"[1]/host", "old"}};
    const values      content{{"[0]/host", "h"}, {"[0]/node[0]/port", "1"}, {"[0]/node[1]/port", "2"}, {"[0]/node[1]/tag[0]", "a"}, {"[0]/tag[0]", "b"}, {"[1]/host", "i"}};
    const load_result from = loaded(content);
    CHECK(rendered(from) == flags{"--cluster-server[0]-host=h", "--cluster-server[0]-node-0-port=1", "--cluster-server[0]-node-1-port=2", "--cluster-server[0]-node-1-tag[0]=a", "--cluster-server[0]-tag[0]=b", "--cluster-server[1]-host=i"});
    for(const argv::emitter &form : {argv::emitter{}, anchored("cluster"), argv::emitter{cli_delimiter::parse("__").value(), {}, {}}})
        CHECK(replayed_in_any_order(base, rendered(from, form), form) == outcome(from));
}

// docs/cli-grammar.md, "Flat replay and repeated anchors".
TEST_CASE("a list in the flags replaces a longer one of the base", "[schema][strain][replay]")
{
    const values longer{{"a/tag[0]", "x"}, {"a/tag[1]", "y"}, {"a/tag[2]", "z"}};
    const flags  selected = rendered(loaded({{"a/tag[0]", "n"}}, {.selection = "a"}));
    CHECK(selected == flags{"--cluster-server-name=a", "--cluster-server-tag[0]=n"});
    CHECK(replayed(servers(longer), selected, {.selection = "a"}) == "loaded cluster/server/name=a cluster/server/tag[0]=n");
    const values several{{"[0]/node[0]/tag[0]", "x"}, {"[0]/node[0]/tag[1]", "y"}, {"[0]/tag[0]", "z"}, {"[0]/tag[1]", "w"}};
    const flags  numbered = rendered(loaded({{"[0]/node[0]/tag[0]", "n"}, {"[0]/tag[0]", "m"}}));
    CHECK(replayed_in_any_order(several, numbered) == "loaded cluster/server[0]/node[0]/tag[0]=n cluster/server[0]/tag[0]=m");
}
