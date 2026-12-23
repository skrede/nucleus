#include "argv/plain_ordinal_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/argv/argv_emitter.h"

#include "nucleus/schema/schema.h"

#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <sstream>

using namespace nucleus;
using namespace nucleus::plain_ordinal_test;

namespace {

using flags = std::vector<std::string>;

const std::string read_only = "layering_violation: identity field 'cluster/server/name' is read-only";
const std::string inside    = "${rel:route[0]/port}";
const std::string outside   = "${abs:cluster/node[0]/port}";

std::string shared_by(const std::string &text, const std::string &first, const std::string &second)
{
    return "layering_violation: unique field 'user' in container 'cluster/server' has duplicate value '" + text + "' across instances: '" + first + "', '" + second + "'";
}

values with_keys(values base)
{
    base.insert(base.end(), {{"server/a/name", "a"}, {"server/b/name", "b"}});
    return base;
}

values joined(values base, const values &more)
{
    base.insert(base.end(), more.begin(), more.end());
    return base;
}

std::string loaded_over(const values &base, const flags &given, const std::string &selected, strain_scope_policy scope = strain_scope_policy::space_open_container_closed)
{
    return loaded(ordinal_space(), {.selection = selected, .scope = scope}, runtime_layer(base), argv_layer(given));
}

// What a layer gives beside the key field counts for that server alone (docs/api-using.md, "Keying model: primary key, uniqueness,
// strains"), so `other` cannot be selected, and an ordinal in a bracket gives the verdict that a plain one gives.
void check_flag_for(const std::string &server, const values &base, const std::string &slot, const std::string &text, const std::string &expected)
{
    const std::string other = server == "a" ? "b" : "a";
    for(const values &content : {base, with_keys(base)})
        for(const strain_scope_policy scope : policies)
            for(const std::string ordinal : {"-0-port=", "[0]-port="})
            {
                const flags given{"--cluster-server-name=" + server, slot + ordinal + text};
                CAPTURE(scope, given, content.size());
                CHECK(loaded_over(content, given, server, scope) == expected);
                CHECK(loaded_over(content, given, other, scope).starts_with(read_only));
            }
}

values routes(const std::string &a, const std::string &b) { return {{"server/a/route[0]/port", a}, {"server/b/route[0]/port", b}}; }

values users(const std::string &a, const std::string &b) { return {{"server/a/user", a}, {"server/b/user", b}}; }

const std::string route_flag = "--cluster-server-route";
const std::string node_flag  = "--cluster-node";

std::string server_document(const std::string &name, const std::string &port)
{
    return "<server name=\"" + name + "\"><user>u-" + inside + "</user><route><id>x</id><port>" + port + "</port></route></server>";
}

flags rendered(const load_result &result)
{
    REQUIRE(result);
    const auto text = argv::render_document(*result);
    REQUIRE(text);
    flags              given;
    std::istringstream lines(*text);
    for(std::string line; std::getline(lines, line);)
        given.push_back(line);
    return given;
}

// Each server is given as its key and the name that it loads.
void check_replay(const std::string &first, const std::string &second, const values &servers)
{
    const std::string text     = "<cluster>" + server_document(first, "1") + server_document(second, "2") + "</cluster>";
    const auto        document = [&text]
    { return source_handle(xml_source::from(xml_source_options::of_string(text))); };
    for(const merge_mode mode : {merge_mode::replace_by_ordinal, merge_mode::replace_by_key})
        for(const auto &[server, name] : servers)
        {
            const config_space space = ordinal_space(mode);
            const load_options options{.selection = server};
            const std::string  port     = server == first ? "1" : "2";
            const std::string  expected = "loaded name=" + name + " route[0]/id=x route[0]/port=" + port + " user=u-" + port;
            CAPTURE(mode, server);
            CHECK(loaded(space, options, document()) == expected);
            const flags given = rendered(load_config(space, source_stack{document()}, options));
            CHECK(loaded(space, options, document(), argv_layer(given)) == expected);
        }
}

}

TEST_CASE("a flag for one server leaves what the other derives from its own routes", "[schema][unique][argv]")
{
    const values base = joined(routes("1", "2"), users(inside, inside));
    check_flag_for("a", base, route_flag, "1", "loaded name=a route[0]/port=1 user=1");
    check_flag_for("a", base, route_flag, "2", shared_by("2", "a", "b"));
    check_flag_for("b", base, route_flag, "2", "loaded name=b route[0]/port=2 user=2");
}

TEST_CASE("a flag for one server hides no value that both servers load", "[schema][unique][argv]")
{
    check_flag_for("a", joined(routes("1", "9"), users("9", inside)), route_flag, "5", shared_by("9", "a", "b"));
    check_flag_for("b", joined(routes("9", "1"), users(inside, "9")), route_flag, "5", shared_by("9", "a", "b"));
}

TEST_CASE("a flag for one server leaves what the other reads outside the servers", "[schema][unique][argv]")
{
    check_flag_for("a", joined({{"node[0]/port", "2"}}, users("9", outside)), node_flag, "9", "loaded node[0]/port=9 name=a user=9");
    check_flag_for("a", joined({{"node[0]/port", "9"}}, users("9", outside)), node_flag, "2", shared_by("9", "a", "b"));
}

TEST_CASE("two servers that read one slot outside compare what a flag for one of them leaves each", "[schema][unique][argv]")
{
    const values base = joined({{"node[0]/port", "2"}}, users(outside, outside));
    check_flag_for("a", base, node_flag, "9", "loaded node[0]/port=9 name=a user=9");
    check_flag_for("b", base, node_flag, "9", "loaded node[0]/port=9 name=b user=9");
    check_flag_for("a", joined(base, {{"server/c/user", "9"}}), node_flag, "9", shared_by("9", "a", "c"));
    check_flag_for("a", joined(base, {{"server/c/user", "2"}}), node_flag, "9", shared_by("2", "b", "c"));
}

TEST_CASE("a flag layer that names no server counts for every server", "[schema][unique][argv]")
{
    for(const std::string ordinal : {"-0-port=", "[0]-port="})
        for(const std::string selected : {"a", "b"})
        {
            CAPTURE(ordinal, selected);
            CHECK(loaded_over(joined(routes("1", "2"), users(inside, inside)), {route_flag + ordinal + "1"}, selected) == shared_by("1", "a", "b"));
            CHECK(loaded_over(joined({{"node[0]/port", "2"}}, users("9", outside)), {node_flag + ordinal + "9"}, selected) == shared_by("9", "a", "b"));
        }
}

// Each flag layer is judged by the key field that it gives itself.
TEST_CASE("a flag layer that names a server leaves another flag layer to every server", "[schema][unique][argv]")
{
    const values base  = joined(routes("1", "2"), users(inside, inside));
    const auto   above = [&base](const std::string &shared, const std::string &named)
    {
        return loaded(ordinal_space(), {.selection = "a"}, runtime_layer(base), argv_layer({route_flag + "-0-port=" + shared}),
                      argv_layer({"--cluster-server-name=a", route_flag + "-0-port=" + named}));
    };
    CHECK(above("5", "7") == "loaded name=a route[0]/port=7 user=7");
    CHECK(above("5", "5") == shared_by("5", "a", "b"));
}

// The verdict must not depend on the order of the flags.
TEST_CASE("a flag for a slot that a server lacks hides none of its other flags", "[schema][unique][argv]")
{
    const std::string slot   = route_flag + "-1-port=5";
    const std::string method = route_flag + "-0-method=w";
    const values      base{{"server/a/route[0]/port", "1"}, {"server/a/route[1]/port", "3"}, {"server/a/user", "w"}, {"server/b/route[0]/method", "g"}, {"server/b/user", "${rel:route[0]/method}"}};
    for(const flags &given : {flags{slot, method}, flags{method, slot}})
    {
        CAPTURE(given);
        CHECK(loaded_over(base, given, "a") == shared_by("w", "a", "b"));
    }
}

// docs/cli-grammar.md, "Flat replay and repeated anchors".
TEST_CASE("the flags of a server whose unique field derives from its routes replay over a document", "[schema][unique][argv][xml]")
{
    check_replay("a", "b", {{"a", "a"}, {"b", "b"}});
    check_replay("${rel:user}", "${server.user}", {{"${rel:user}", "u-1"}, {"${server.user}", "u-2"}});
}
