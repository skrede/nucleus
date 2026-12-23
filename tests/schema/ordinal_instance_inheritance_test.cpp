#include "known_failing/load_test_support.h"

#include "nucleus/config_space.h"
#include "nucleus/strain_scope.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"
#include "nucleus/schema/constraint_group.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/keyspace/provenance.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <algorithm>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using values = std::vector<std::pair<std::string, std::string>>;

constexpr strain_scope_policy policies[] = {strain_scope_policy::file_level, strain_scope_policy::space_open_container_closed, strain_scope_policy::container_open_until_next_strain};

// cluster / server (keyed by name) / {host, user (unique), auth / {token, cert}, tag[], node[] / {label, port}, route[] / id, link[] / id}
config_space_builder declared()
{
    const anchor         server = anchor::keyspace("cluster/server");
    const anchor         auth   = anchor::keyspace("cluster/server/auth");
    const anchor         node   = anchor::keyspace("cluster/server/node");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server), element("host", server),
                                      unique_element("user", server), element("auth", server), element("token", auth), element("cert", auth), repeated_element("tag", server),
                                      repeated_element("node", server), element("label", node), element("port", node), repeated_element("route", server),
                                      element("id", anchor::keyspace("cluster/server/route")), repeated_element("link", server), element("id", anchor::keyspace("cluster/server/link"))})
        REQUIRE(builder.register_element(each));
    return builder;
}

config_space servers()
{
    config_space_builder builder = declared();
    REQUIRE(builder.register_element(element("port", anchor::keyspace("cluster/server"))));
    return builder_result_test::built(builder);
}

load_result loaded(const config_space &space, std::vector<values> layers, const load_options &options = {})
{
    source_stack stack;
    for(values &layer : layers)
    {
        for(auto &[path, text] : layer)
            path.insert(0, "cluster/");
        stack.push_back(source_handle(runtime_source(std::move(layer))));
    }
    return load_config(space, stack, options);
}

std::string shown(const load_result &result)
{
    std::string text = outcome_with_reason(result);
    for(std::size_t at = text.find("cluster/"); at != std::string::npos; at = text.find("cluster/", at))
        text.erase(at, 8);
    return text;
}

std::string shown(std::vector<values> layers) { return shown(loaded(servers(), std::move(layers))); }

std::string refused(const std::string &reason) { return "schema_violation: schema validation failed:\n  - " + reason; }

}

// docs/api-using.md, the keying model: content that names no instance is a template that every instance inherits, and the template
// itself is not in the result.
TEST_CASE("every instance named by ordinal inherits the content that names none", "[schema][ordinal][inheritance]")
{
    const load_result result = loaded(servers(), {{{"server/host", "h"}}, {{"server[0]/port", "1"}, {"server[1]/port", "2"}}});
    CHECK(shown(result) == "loaded server[0]/host=h server[0]/port=1 server[1]/host=h server[1]/port=2");
    REQUIRE(result);
    for(const std::string path : {"cluster/server[0]/host", "cluster/server[1]/host"})
    {
        const origin *inherited = result->provenance_of(path);
        REQUIRE(inherited != nullptr);
        CHECK(inherited->layer == "stack[0]");
        CHECK(inherited->rank < result->provenance_of("cluster/server[1]/port")->rank);
    }
    CHECK(result->provenance_of("cluster/server/host") == nullptr);
}

TEST_CASE("a layer that gives a field with and without an ordinal leaves the instance its own value", "[schema][ordinal][inheritance]")
{
    CHECK(shown({{{"server/host", "h"}, {"server[0]/host", "i"}}}) == "loaded server[0]/host=i");
    CHECK(shown({{{"server[0]/host", "i"}, {"server/host", "h"}}}) == "loaded server[0]/host=i");
    CHECK(shown({{{"server/host", "h"}, {"server[0]/host", "i"}, {"server[10]/port", "1"}}}) == "loaded server[0]/host=i server[10]/host=h server[10]/port=1");
}

TEST_CASE("content of a higher layer that names no instance replaces the value of each", "[schema][ordinal][inheritance]")
{
    for(const strain_scope_policy scope : policies)
    {
        CAPTURE(scope);
        CHECK(shown(loaded(servers(), {{{"server[0]/host", "1"}}, {{"server/host", "9"}}}, {.scope = scope})) == "loaded server[0]/host=9");
        CHECK(shown(loaded(servers(), {{{"server/host", "9"}}, {{"server[0]/host", "1"}}}, {.scope = scope})) == "loaded server[0]/host=1");
    }
}

TEST_CASE("a repeated instance is inherited whole or not at all", "[schema][ordinal][inheritance]")
{
    const values nodes{{"server/node[0]/port", "80"}, {"server/node[1]/port", "443"}};
    CHECK(shown({nodes, {{"server[0]/node[0]/label", "x"}}}) == "loaded server[0]/node[0]/label=x server[0]/node[1]/port=443");
    CHECK(shown({{{"server/node[0]/port", "80"}, {"server/node[1]/port", "443"}, {"server[0]/node[0]/label", "x"}}}) == "loaded server[0]/node[0]/label=x server[0]/node[1]/port=443");
    CHECK(shown({{{"server[0]/node[0]/label", "x"}}, nodes}) == "loaded server[0]/node[0]/port=80 server[0]/node[1]/port=443");
    CHECK(shown({{{"server/tag", "a"}, {"server/tag", "b"}, {"server[0]/tag", "c"}, {"server[1]/host", "h"}}}) ==
          "loaded server[0]/tag[0]=c server[1]/host=h server[1]/tag[0]=a server[1]/tag[1]=b");
    CHECK(shown({{{"server/tag[0]", "a"}, {"server/tag[1]", "b"}, {"server[0]/tag[0]", "c"}, {"server[1]/host", "h"}}}) ==
          "loaded server[0]/tag[0]=c server[0]/tag[1]=b server[1]/host=h server[1]/tag[0]=a server[1]/tag[1]=b");
}

TEST_CASE("the nodes of an instance named by ordinal keep their ordinals", "[schema][ordinal][inheritance]")
{
    CHECK(shown({{{"server/host", "h"}, {"server[0]/node[2]/port", "1"}}}) == "loaded server[0]/host=h server[0]/node[2]/port=1");
}

// docs/api-using.md: the template is not in the result, so a reference from elsewhere has to name an instance.
TEST_CASE("a reference in the template reads the instance that inherits it", "[schema][ordinal][inheritance]")
{
    config_space_builder builder = declared();
    REQUIRE(builder.register_element(element("label", anchor::keyspace("cluster"))));
    const config_space space = builder_result_test::built(builder);
    const values       hosts{{"server/host", "h"}, {"server/user", "${rel:host}"}, {"server[0]/tag", "t"}, {"server[1]/host", "i"}};
    const auto         labeled = [&](const std::string &label)
    { return shown(loaded(space, {hosts, {{"label", label}}})); };
    CHECK(labeled("${rel:server[1]/host}") == "loaded label=i server[0]/host=h server[0]/tag[0]=t server[0]/user=h server[1]/host=i server[1]/user=i");
    CHECK(labeled("${rel:server/host}").starts_with("unresolved_token"));
}

TEST_CASE("content that names no instance loads as written when nothing names one", "[schema][ordinal][inheritance]")
{
    CHECK(shown({{{"server/host", "h"}, {"server/node[1]/port", "1"}}}) == "loaded server/host=h server/node[1]/port=1");
}

// docs/constraint-groups.md: a minimum is checked on every instance of the container that multiplies the anchor.
TEST_CASE("a minimum counts what an instance inherits", "[schema][ordinal][inheritance]")
{
    config_space_builder builder = declared();
    REQUIRE(builder.register_constraint_group(exclusion_group("credentials", anchor::keyspace("cluster/server/auth")).members({"token", "cert"}).exactly(1)));
    const config_space space = builder_result_test::built(builder);
    const std::string  both  = refused("constraint group 'credentials' on 'server[0]/auth' requires exactly 1 active member(s) but 2 are active: 'token', 'cert'");
    CHECK(shown(loaded(space, {{{"server/auth/token", "t"}, {"server[0]/auth/cert", "c"}}})) == both);
    CHECK(shown(loaded(space, {{{"server/auth/token", "t"}, {"server[0]/auth/cert", "c"}, {"server[1]/host", "h"}}})) == both);
    CHECK(shown(loaded(space, {{{"server/auth/token", "t"}, {"server[0]/host", "h"}}})) == "loaded server[0]/auth/token=t server[0]/host=h");
}

TEST_CASE("an inherited value satisfies a required field", "[schema][ordinal][inheritance]")
{
    config_space_builder builder = declared();
    REQUIRE(builder.register_element(required_element("port", anchor::keyspace("cluster/server"))));
    CHECK(shown(loaded(builder_result_test::built(builder), {{{"server/port", "1"}, {"server[0]/host", "h"}, {"server[1]/host", "i"}}})) ==
          "loaded server[0]/host=h server[0]/port=1 server[1]/host=i server[1]/port=1");
}

TEST_CASE("two instances that inherit one value of a unique field are refused", "[schema][ordinal][inheritance]")
{
    CHECK(shown({{{"server/user", "u"}, {"server[0]/host", "h"}, {"server[1]/host", "i"}}}) ==
          refused("unique field 'server/user' has duplicate value 'u' across sibling instances 'server[0]/user', 'server[1]/user'"));
}

TEST_CASE("an inherited identifier competes with those of each instance", "[schema][ordinal][inheritance]")
{
    config_space_builder builder = declared();
    REQUIRE(builder.register_identity_group(identity_group("ids", anchor::keyspace("cluster/server")).members({"route", "link"}).field("id")));
    const config_space space = builder_result_test::built(builder);
    CHECK(shown(loaded(space, {{{"server/route[0]/id", "r"}, {"server[0]/host", "h"}, {"server[1]/link[0]/id", "r"}}})) ==
          refused("identity group 'ids': identifier 'id'='r' is not unique within the slice -- declared by 'server[1]/route[0]/id' (element-type 'route'), "
                  "'server[1]/link[0]/id' (element-type 'link')"));
    CHECK(shown(loaded(space, {{{"server/route[0]/id", "q"}, {"server[0]/link[0]/id", "r"}, {"server[1]/link[0]/id", "r"}}})) ==
          "loaded server[0]/link[0]/id=r server[0]/route[0]/id=q server[1]/link[0]/id=r server[1]/route[0]/id=q");
}

TEST_CASE("a space that declares nothing refuses one path in two storage shapes", "[schema][ordinal][inheritance]")
{
    config_space_builder builder;
    CHECK(shown(loaded(builder_result_test::built(builder), {{{"server/host", "h"}, {"server[0]/host", "i"}}})).starts_with("schema_violation: canonical path 'server/host'"));
}
