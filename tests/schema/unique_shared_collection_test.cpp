#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/strain_scope.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/argv/argv_source.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using values = std::vector<std::pair<std::string, std::string>>;

constexpr strain_scope_policy file_level = strain_scope_policy::file_level;
constexpr strain_scope_policy policies[] = {file_level, strain_scope_policy::space_open_container_closed, strain_scope_policy::container_open_until_next_strain};

// The server `a` comes from the base document and `b` from the one that extends it.
struct two_documents
{
    merge_mode               mode;
    values                   base;
    values                   top;
    std::vector<std::string> flags;
};

// cluster / {tag[], peer[] merged by id / {port}, node[] / {label, tag[], link[] merged by id / {port}}, server (keyed by name) / {user, route[] / port}}
config_space server_space(merge_mode mode, bool unique)
{
    const anchor         cluster = anchor::keyspace("cluster");
    const anchor         node    = anchor::keyspace("cluster/node");
    const anchor         server  = anchor::keyspace("cluster/server");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), repeated_element("tag", cluster), merging(repeated_element("peer", cluster), mode),
                                      element("id", anchor::keyspace("cluster/peer")), element("port", anchor::keyspace("cluster/peer")), repeated_element("node", cluster), element("label", node),
                                      repeated_element("tag", node), merging(repeated_element("link", node), mode), element("id", anchor::keyspace("cluster/node/link")),
                                      element("port", anchor::keyspace("cluster/node/link")), element("server", cluster), primary_key_element("name", server),
                                      unique ? unique_element("user", server) : element("user", server), repeated_element("route", server), element("port", anchor::keyspace("cluster/server/route"))})
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_identity_group(identity_group("peers", cluster).members({"peer"}).field("id")));
    REQUIRE(builder.register_identity_group(identity_group("links", node).members({"link"}).field("id")));
    return builder_result_test::built(builder);
}

load_result load_of(const two_documents &input, bool unique, strain_scope_policy scope, const std::string &selected)
{
    load_options options;
    options.selection      = selected;
    options.scope          = scope;
    options.document_paths = {"base", "top"};
    options.make_document  = [&input](const std::string &path)
    { return source_handle(runtime_source(path == "base" ? input.base : input.top)); };
    return load_config(server_space(input.mode, unique), source_stack{argv_source(input.flags)}, options);
}

std::string user_of(const load_result &loaded) { return loaded ? loaded->get("cluster/server/user").value_or("no user") : outcome_with_reason(loaded); }

// A third server that states the text is refused beside `server` and no other, whichever of the two is selected.
void check_compared_as(two_documents input, strain_scope_policy scope, const std::string &server, const std::string &text)
{
    input.base.emplace_back("cluster/server/z/user", text);
    for(const std::string &selected : {server, std::string("z")})
        CHECK(outcome_with_reason(load_of(input, true, scope, selected)) ==
              "layering_violation: unique field 'user' in container 'cluster/server' has duplicate value '" + text + "' across instances: '" + server + "', 'z'");
}

// Each server is compared as the text that it loads where no field is unique.
void check_servers(two_documents input, strain_scope_policy scope, const std::string &user, const std::string &a, const std::string &b)
{
    input.base.emplace_back("cluster/server/a/user", "a:" + user);
    input.top.emplace_back("cluster/server/b/user", "b:" + user);
    for(const auto &[server, text] : values{{"a", "a:" + a}, {"b", "b:" + b}})
    {
        CAPTURE(scope, input.mode, input.flags, server);
        CHECK(user_of(load_of(input, false, scope, server)) == text);
        CHECK(user_of(load_of(input, true, scope, server)) == text);
        check_compared_as(input, scope, server, text);
    }
}

const std::string peers = "${abs:cluster/peer[1]/port} ${abs:cluster/peer[2]/port ?? none}";
const std::string tags  = "${abs:cluster/tag[1]} ${abs:cluster/tag[2] ?? none}";
const std::string nodes = "${abs:cluster/node[0]/link[0]/port} ${abs:cluster/node[0]/tag[0]} ${abs:cluster/node[0]/tag[1] ?? none}";

}

TEST_CASE("servers of two documents read one keyed collection as each of them loads it", "[schema][unique][keyed]")
{
    const values        base{{"cluster/peer[0]/id", "x"}, {"cluster/peer[0]/port", "1"}, {"cluster/peer[1]/id", "y"}, {"cluster/peer[1]/port", "2"}};
    const two_documents united{merge_mode::unite, base, {{"cluster/peer[0]/id", "z"}, {"cluster/peer[0]/port", "3"}}, {}};
    const two_documents replaced{merge_mode::replace_by_key, base, {{"cluster/peer[0]/id", "y"}, {"cluster/peer[0]/port", "9"}, {"cluster/peer[1]/id", "z"}, {"cluster/peer[1]/port", "3"}}, {}};
    for(const strain_scope_policy scope : policies)
    {
        check_servers(united, scope, peers, scope == file_level ? "2 none" : "2 3", "2 3");
        check_servers(replaced, scope, peers, scope == file_level ? "2 none" : "9 3", "9 3");
    }
}

TEST_CASE("servers of two documents read one list written with ordinals as each of them loads it", "[schema][unique][leaf_list]")
{
    const two_documents input{merge_mode::unite, {{"cluster/tag[0]", "p"}, {"cluster/tag[3]", "q"}}, {{"cluster/tag[1]", "r"}}, {}};
    for(const strain_scope_policy scope : policies)
        check_servers(input, scope, tags, scope == file_level ? "q none" : "r q", "r q");
}

TEST_CASE("servers of two documents read a collection in a replaced instance as each of them loads it", "[schema][unique][keyed]")
{
    two_documents input{merge_mode::unite,
                        {{"cluster/node[0]/label", "L"}, {"cluster/node[0]/link[0]/id", "x"}, {"cluster/node[0]/link[0]/port", "1"}, {"cluster/node[0]/tag[0]", "p"}, {"cluster/node[0]/tag[2]", "q"}},
                        {{"cluster/node[0]/label", "N"}, {"cluster/node[0]/link[0]/id", "y"}, {"cluster/node[0]/link[0]/port", "2"}, {"cluster/node[0]/tag[5]", "r"}},
                        {}};
    for(const merge_mode mode : {merge_mode::unite, merge_mode::replace_by_key})
    {
        input.mode = mode;
        for(const strain_scope_policy scope : policies)
            check_servers(input, scope, nodes, scope == file_level ? "1 p q" : "2 r none", "2 r none");
    }
}

TEST_CASE("servers of two documents read what a flag overrides as each of them loads it", "[schema][unique][argv]")
{
    const two_documents input{merge_mode::replace_by_key,
                              {{"cluster/peer[0]/id", "x"}, {"cluster/peer[1]/id", "y"}, {"cluster/peer[1]/port", "2"}, {"cluster/node[0]/tag[0]", "p"}, {"cluster/node[0]/tag[2]", "q"}},
                              {{"cluster/peer[0]/id", "z"}, {"cluster/peer[0]/port", "3"}, {"cluster/node[0]/tag[1]", "r"}},
                              {"--cluster-peer-1-port=7", "--cluster-node-0-tag[1]=t"}};
    for(const strain_scope_policy scope : policies)
    {
        check_servers(input, scope, peers, scope == file_level ? "7 none" : "7 3", "7 3");
        check_servers(input, scope, "${abs:cluster/node[0]/tag[1]} ${abs:cluster/node[0]/tag[2] ?? none}", scope == file_level ? "t none" : "t q", "t q");
    }
}

// What a layer gives beside the key field counts for that server alone (docs/api-using.md).
TEST_CASE("a collection from the layer that gives the key of one server is read by that server alone", "[schema][unique][keyed]")
{
    two_documents input{merge_mode::replace_by_key, {{"cluster/peer[0]/id", "x"}, {"cluster/peer[0]/port", "1"}, {"cluster/tag[0]", "p"}}, {}, {"--cluster-server-name=a", "--cluster-tag[0]=t"}};
    for(const std::string server : {"a", "b"})
        input.base.emplace_back("cluster/server/" + server + "/user", server + ":${abs:cluster/tag[0]}");
    for(const strain_scope_policy scope : policies)
    {
        CHECK(user_of(load_of(input, true, scope, "a")) == "a:t");
        for(const auto &[server, text] : values{{"a", "a:t"}, {"b", "b:p"}})
        {
            two_documents beside = input;
            beside.base.emplace_back("cluster/server/z/user", text);
            CAPTURE(scope, server);
            CHECK(outcome_with_reason(load_of(beside, true, scope, "a")) ==
                  "layering_violation: unique field 'user' in container 'cluster/server' has duplicate value '" + text + "' across instances: '" + server + "', 'z'");
        }
    }
}

// The verdict must not depend on the order of the flags.
TEST_CASE("a flag for a slot that one server lacks hides no other flag from what it reads", "[schema][unique][argv]")
{
    const std::string slot  = "--cluster-server-route-0-port=5";
    const std::string label = "--cluster-node-0-label=w";
    two_documents     input{merge_mode::unite,
                            {{"cluster/node[0]/label", "L"}, {"cluster/server/a/route[0]/port", "1"}, {"cluster/server/a/user", "w"}, {"cluster/server/b/user", "${abs:cluster/node[0]/label}"}},
                            {},
                            {}};
    for(const std::vector<std::string> &flags : {std::vector<std::string>{slot, label}, std::vector<std::string>{label, slot}})
    {
        input.flags = flags;
        CAPTURE(flags);
        CHECK(outcome_with_reason(load_of(input, true, file_level, "a")) == "layering_violation: unique field 'user' in container 'cluster/server' has duplicate value 'w' across instances: 'a', 'b'");
    }
}
