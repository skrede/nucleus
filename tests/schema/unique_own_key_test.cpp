#include "support/environment_test_support.h"

#include "argv/plain_ordinal_test_support.h"

#include "nucleus/config.h"
#include "nucleus/strain_scope.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>

using namespace nucleus;
using namespace nucleus::plain_ordinal_test;

namespace {

using documents = std::vector<values>;

const std::string token = "${env.NUCLEUS_TEST_SERVER}";

// cluster / {label, server (keyed by name) / {host, port, user}}
config_space server_space(const schema_element &user)
{
    const anchor         parent = anchor::keyspace("cluster/server");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("label", anchor::keyspace("cluster")), element("server", anchor::keyspace("cluster")),
                                      primary_key_element("name", parent), element("host", parent), element("port", parent), user})
        REQUIRE(builder.register_element(each));
    return builder_result_test::built(builder);
}

load_result chained(const schema_element &user, const documents &chain, const values &flat, const std::string &selected)
{
    load_options options{.selection = selected, .scope = strain_scope_policy::file_level};
    for(std::size_t each = 0; each < chain.size(); ++each)
        options.document_paths.push_back(std::to_string(each));
    options.make_document = [&chain](const std::string &path)
    { return runtime_layer(chain[std::stoul(path)]); };
    source_stack stack;
    stack.push_back(runtime_layer(flat));
    return load_config(server_space(user), stack, options);
}

// Whether `a` and the other server load one user, as two separate loads without `unique` show.
bool share_a_user(const documents &chain, const values &flat, const std::string &server)
{
    const schema_element plain = element("user", anchor::keyspace("cluster/server"));
    const load_result    a     = chained(plain, chain, flat, "a");
    const load_result    other = chained(plain, chain, flat, server);
    REQUIRE(a);
    return other && a->get("cluster/server/user") == other->get("cluster/server/user");
}

std::string duplicate(const std::string &server)
{
    return "layering_violation: unique field 'user' in container 'cluster/server' has duplicate value 'x' across instances: '" + server + "', 'a'";
}

// The middle document stays out of `a` and gives the other server its host if `key` names that one.
struct kept_out
{
    std::string key;
    std::string server;
    std::string own;
    std::string port;
};

std::string compared(const kept_out &input, bool above = false)
{
    environment_test::set_variable("NUCLEUS_TEST_SERVER", "web");
    const std::string server = "server/" + input.server;
    const values      name   = input.own.empty() ? values{} : values{{server + "/name", input.own}};
    documents         chain{
                    {{"label", "web"}, {"server/a/user", "x"}}, {{"server/name", input.key}, {"server/host", "x"}}, {{server + "/user", "${rel:host}"}, {server + "/port", input.port}}};
    if(!above)
        chain.back().insert(chain.back().end(), name.begin(), name.end());
    const values      flat   = above ? name : values{};
    const load_result result = chained(unique_element("user", anchor::keyspace("cluster/server")), chain, flat, "a");
    CHECK(result.has_value() != share_a_user(chain, flat, input.server));
    return result ? "loads" : known_failing::outcome_with_reason(result);
}

}

// A path is not expanded, but the key field that a document writes for its server is. The comparison reads what each server would load
// (docs/api-using.md, "Keying model: primary key, uniqueness, strains").
TEST_CASE("a kept-out key is compared with the key field that the other server writes itself", "[schema][unique][identity]")
{
    for(const std::string key : {"web", "${env.NUCLEUS_TEST_SERVER}", "${abs:cluster/label}"})
    {
        CAPTURE(key);
        CHECK(compared({key, token, token, "1"}) == duplicate(token));
    }
    const std::string numbered = token + "${rel:port}";
    CHECK(compared({"web1", numbered, numbered, "1"}) == duplicate(numbered));
}

TEST_CASE("a kept-out key that differs from the key field of the other server names none there", "[schema][unique][identity]")
{
    CHECK(compared({"api", token, token, "1"}) == "loads");
    CHECK(compared({"${rel:port}", token, token, "api"}) == "loads");
    const std::string numbered = token + "${rel:port}";
    CHECK(compared({"web1", numbered, numbered, "2"}) == "loads");
}

// Such a server cannot load, since the kept-out document leaves its name open.
TEST_CASE("a kept-out key gives nothing to a server that only a path names by a token", "[schema][unique][identity]")
{
    CHECK(compared({"web", token, "", "1"}) == "loads");
}

// The key field stays with its instance whatever the scope policy says about the layer that writes it.
TEST_CASE("a key field that a later source writes for the other server is compared too", "[schema][unique][identity]")
{
    CHECK(compared({"web", token, token, "1"}, true) == duplicate(token));
    CHECK(compared({"api", token, token, "1"}, true) == "loads");
}
