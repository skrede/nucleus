#include "argv/plain_ordinal_test_support.h"

#include "nucleus/strain_scope.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/tokenizer/tree_tokenizer.h"

#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>

using namespace nucleus;
using namespace nucleus::plain_ordinal_test;

namespace {

using documents = std::vector<values>;

const std::string label      = "${abs:cluster/label}";
const std::string read_only  = "layering_violation: identity field 'cluster/server/name' is read-only";
const std::string disagrees  = "schema_violation: schema validation failed:\n  - primary-key value 'a' at 'cluster/server/name' disagrees with the instance 'b'";
const std::string unresolved = "unresolved_token: reference resolution failed for 'cluster/server/name'";

std::string shared_by(const std::string &text, const std::string &servers = "'a', 'b'")
{
    return "layering_violation: unique field 'user' in container 'cluster/server' has duplicate value '" + text + "' across instances: " + servers;
}

// cluster / {label, server (keyed by name) / {host, port, user (unique), node[] / port, route[] merged by id}}
config_space_builder server_schema()
{
    const anchor         server = anchor::keyspace("cluster/server");
    config_space_builder builder;
    for(const schema_element &each :
        {element("cluster", anchor::root()), element("label", anchor::keyspace("cluster")), element("server", anchor::keyspace("cluster")), primary_key_element("name", server), element("host", server),
         element("port", server), unique_element("user", server), repeated_element("node", server), element("port", anchor::keyspace("cluster/server/node")),
         merging(repeated_element("route", server), merge_mode::unite), element("id", anchor::keyspace("cluster/server/route"))})
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_identity_group(identity_group("routes", server).members({"route"}).field("id")));
    return builder;
}

config_space server_space() { return builder_result_test::built(server_schema()); }

std::string chained(const config_space &space, const documents &chain, const std::string &selected)
{
    load_options options{.selection = selected, .scope = strain_scope_policy::file_level};
    for(std::size_t each = 0; each < chain.size(); ++each)
        options.document_paths.push_back(std::to_string(each));
    options.make_document = [&chain](const std::string &path)
    { return runtime_layer(chain[std::stoul(path)]); };
    return loaded(space, options);
}

std::string over_two_servers(const std::string &selected, source_handle above)
{
    return loaded(server_space(), {.selection = selected}, runtime_layer({{"label", "a"}, {"server/a/user", "u"}, {"server/b/user", "w"}}), std::move(above));
}

// The base gives the label and the server `a`, the middle document gives the key field, and the server `b` comes last.
struct kept_out_key
{
    std::string literal;
    std::string reference;
    values      base;
    values      middle;
    values      top;
    std::string expected;
};

void check(const kept_out_key &input)
{
    for(const std::string &key : {input.literal, input.reference})
    {
        values middle = input.middle;
        middle.emplace_back("server/name", key);
        CAPTURE(key);
        CHECK(chained(server_space(), {input.base, middle, input.top}, "a") == input.expected);
    }
}

const values b_by_host{{"server/b/user", "${rel:host}"}};

}

// What a layer gives beside a key field counts for the server that the key resolves to alone (docs/api-using.md, "Keying model: primary key,
// uniqueness, strains"), so a reference gives the verdict of the literal that it resolves to.
TEST_CASE("a layer that names the selected server by a reference counts for it alone", "[schema][unique][identity]")
{
    for(const std::string &key : {std::string("a"), label})
    {
        CAPTURE(key);
        for(const bool flags : {true, false})
        {
            const auto load = [&](const std::string &selected, const std::string &user)
            { return over_two_servers(selected, flags ? argv_layer({"--cluster-server-name=" + key, "--cluster-server-user=" + user}) : runtime_layer({{"server/name", key}, {"server/user", user}})); };
            CHECK(load("a", "z") == "loaded label=a name=a user=z");
            CHECK(load("a", "w") == shared_by("w"));
            CHECK(load("b", "z").starts_with(key == "a" ? read_only : disagrees));
        }
        const values own_label{{"label", "a"}, {"server/name", key}, {"server/user", "z"}};
        CHECK(loaded(server_space(), {.selection = "a"}, runtime_layer({{"server/a/user", "u"}, {"server/b/user", "w"}}), runtime_layer(own_label)) == "loaded label=a name=a user=z");
        CHECK(loaded(server_space(), {.selection = "a"}, runtime_layer({{"server/a/user", "u"}, {"server/b/user", "z"}}), runtime_layer(own_label)) == shared_by("z"));
    }
}

TEST_CASE("a flag beside a key by reference hides no value that the other server derives", "[schema][unique][identity][argv]")
{
    const values base{
            {"label", "a"}, {"server/a/node[0]/port", "1"}, {"server/a/user", "9"}, {"server/b/node[0]/port", "9"}, {"server/b/user", "${rel:node[0]/port}"}};
    for(const std::string &key : {std::string("a"), label})
    {
        CAPTURE(key);
        CHECK(loaded(server_space(), {.selection = "a"}, runtime_layer(base), argv_layer({"--cluster-server-name=" + key, "--cluster-server-node-0-port=5"})) == shared_by("9"));
    }
}

// Under file_level a later document gives nothing to `a` without naming it, so only the comparison asks whom its key names.
TEST_CASE("a document that the scope keeps out counts for the server that its key resolves to", "[schema][unique][identity]")
{
    const auto labeled = [](const std::string &server, values more)
    {
        more.emplace_back("label", server);
        more.emplace_back("server/a/user", "x");
        return more;
    };
    const values host_x{{"server/host", "x"}}, host_y{{"server/host", "y"}};
    check({"a", label, labeled("a", {}), host_x, b_by_host, "loaded label=a user=x"});
    check({"a", label, labeled("a", host_x), host_y, b_by_host, shared_by("x")});
    check({"b", label, labeled("b", {}), host_x, b_by_host, shared_by("x")});
    check({"b", label, labeled("b", host_x), host_y, b_by_host, "loaded label=b host=x user=x"});
    check({"b", "${rel:port}", labeled("b", {}), host_x, {{"server/b/user", "${rel:host}"}, {"server/b/port", "b"}}, shared_by("x")});
    check({"c", "${rel:port}", labeled("b", {}), host_x, {{"server/b/user", "${rel:host}"}, {"server/b/port", "c"}}, "loaded label=b user=x"});
    check({"b", label, {{"label", "b"}, {"server/a/user", "y"}}, host_x, {{"server/b/user", "${rel:host}"}, {"server/c/user", "${rel:host}"}}, "loaded label=b user=y"});
}

TEST_CASE("a server named by a reference is compared by its resolved name", "[schema][unique][identity]")
{
    for(const std::string server : {"b", "${rel:port}"})
        for(const bool named : {false, true})
        {
            const std::string duplicate = shared_by("x", server == "b" ? "'a', 'b'" : "'${rel:port}', 'a'");
            CAPTURE(server, named);
            values top{{"server/" + server + "/user", "${rel:host}"}, {"server/" + server + "/port", "b"}};
            if(named)
                top.emplace_back("server/" + server + "/name", server);
            const auto load = [&top](const std::string &key)
            { return chained(server_space(), {{{"label", "b"}, {"server/a/user", "x"}}, {{"server/name", key}, {"server/host", "x"}}, top}, "a"); };
            CHECK(load("c") == "loaded label=b user=x");
            CHECK(load("b") == duplicate);
            CHECK(load(label) == duplicate);
        }
}

// Only the selected instance has to resolve.
TEST_CASE("a kept-out key that does not resolve in another server names none there", "[schema][unique][identity]")
{
    const auto load = [](const values &b, const std::string &selected)
    { return chained(server_space(), {{{"server/a/user", "x"}}, {{"server/name", "${rel:port}"}, {"server/host", "x"}}, b}, selected); };
    CHECK(load(b_by_host, "a") == "loaded user=x");
    CHECK(load(b_by_host, "b") == shared_by("x"));
    CHECK(load({{"server/b/user", "w"}}, "b").starts_with(unresolved));
}

TEST_CASE("a kept-out key that only a tokenizer of the host resolves names no other server", "[schema][unique][identity]")
{
    std::int32_t         calls   = 0;
    config_space_builder builder = server_schema();
    REQUIRE(builder.install_tree_tokenizer(tree_tokenizer("site", [&calls](const tree_access &access) -> token_result
                                                          { ++calls; return std::string(access.field_name); })));
    const config_space space = builder_result_test::built(builder);
    const auto         load  = [&space](const std::string &key, const std::string &selected, const values &top = b_by_host)
    { return chained(space, {{{"server/a/user", "x"}}, {{"server/name", key}, {"server/host", "x"}}, top}, selected); };
    CHECK(load("${site.b}", "a") == "loaded user=x");
    CHECK(load("${site.b}", "a", {{"server/${site.b}/user", "${rel:host}"}}) == "loaded user=x");
    CHECK(load("b", "a") == shared_by("x"));
    CHECK(load("b", "b") == shared_by("x"));
    CHECK(load("${site.b}", "b") == shared_by("x"));
    CHECK(calls == 0);
}

// Beside the route of the middle document `b` cannot load, since `unite` refuses an identifier that it gives and inherits.
TEST_CASE("a kept-out key is read where the content beside it does not fit the other server", "[schema][unique][identity][keyed]")
{
    const values route{{"server/route[0]/id", "r"}};
    const values b_with_route{{"server/b/route[0]/id", "r"}, {"server/b/host", "x"}, {"server/b/user", "${rel:host}"}};
    check({"b", label, {{"label", "b"}, {"server/a/user", "x"}}, route, b_with_route, "loaded label=b user=x"});
    check({"c", label, {{"label", "c"}, {"server/a/user", "x"}}, route, b_with_route, shared_by("x")});
}
