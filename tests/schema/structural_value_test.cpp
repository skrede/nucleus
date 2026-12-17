#include "support/builder_result_test_support.h"

#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/env/env_source.h"

#include "nucleus/argv/argv_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using values = std::vector<std::pair<std::string, std::string>>;

const load_options select_a{.selection = "a"};
const load_options select_none{.selection = "none"};

config_space plain_servers()
{
    config_space_builder builder;
    REQUIRE(builder.register_element(element("cluster", anchor::root())));
    REQUIRE(builder.register_element(element("server", anchor::keyspace("cluster"))));
    REQUIRE(builder.register_element(element("port", anchor::keyspace("cluster/server"))));
    REQUIRE(builder.register_schema("cluster/proxy/port"));
    return builder_result_test::built(builder);
}

// Routes merge by their id; the nodes of a server and the hops of a route are told apart by ordinal.
config_space servers_with_routes(merge_mode mode = merge_mode::unite)
{
    const anchor         below_server = anchor::keyspace("cluster/server");
    const anchor         below_route  = anchor::keyspace("cluster/server/route");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")),
                                      primary_key_element("name", below_server), element("port", below_server),
                                      repeated_element("node", below_server), element("port", anchor::keyspace("cluster/server/node")),
                                      merging(repeated_element("route", below_server), mode), element("id", below_route),
                                      repeated_element("hop", below_route), element("port", anchor::keyspace("cluster/server/route/hop"))})
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_identity_group(identity_group("routes", below_server).members({"route"}).field("id")));
    return builder_result_test::built(builder);
}

// Server a is selected; the values under test belong to server b.
load_result load_beside_a(values others, const load_options &options = select_a)
{
    others.insert(others.begin(), {"cluster/server/a/port", "1"});
    return load_values(servers_with_routes(), std::move(others), options);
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

void check_container(const load_result &result, const std::string &path)
{
    check_refused(result, errc::schema_violation, "path '" + path + "' names a container, which carries no value of its own");
}

void check_unaddressed(const load_result &result, const std::string &path, const std::string &container)
{
    check_refused(result, errc::malformed_source, "key path '" + path + "' addresses repeated container '" + container + "' without naming an instance");
}

}

TEST_CASE("a scalar on a container is refused from every flat source", "[schema][structural]")
{
    const config_space space = plain_servers();
    const values       port{{"cluster/server/port", "1"}};
    for(const std::string value : {"80", ""})
    {
        CAPTURE(value);
        check_container(load_values(space, {{"cluster/server", value}}), "cluster/server");
        check_container(load_config(space, source_stack{runtime_source(port), env_source({{"cluster/server", value}})}), "cluster/server");
        check_container(load_config(space, source_stack{argv_source({"--cluster-server=" + value})}), "cluster/server");
    }
    check_container(load_config(space, source_stack{argv_source({"--cluster-server"})}), "cluster/server");
    check_container(load_values(space, {{"cluster/proxy", "80"}}), "cluster/proxy");
    CHECK(outcome(load_values(space, {{"cluster/server/port", ""}, {"cluster/proxy/port", "2"}})) == "loaded cluster/proxy/port=2 cluster/server/port=");
}

TEST_CASE("a scalar on a collection is refused by the way its instances are told apart", "[schema][structural]")
{
    check_container(load_beside_a({{"cluster/server/b/route", "x"}}), "cluster/server/b/route");
    check_container(load_beside_a({{"cluster/server/b/route[0]", "x"}}), "cluster/server/b/route[0]");
    check_unaddressed(load_beside_a({{"cluster/server/b/node", "x"}}), "cluster/server/b/node", "cluster/server/node");
    check_container(load_beside_a({{"cluster/server/b/node[0]", "x"}}), "cluster/server/b/node[0]");
}

TEST_CASE("a scalar on a container addressed by a plain ordinal is refused without a suggestion", "[schema][structural]")
{
    const load_result result = load_values(servers_with_routes(), {{"cluster/server/node/0", "x"}});
    INFO(outcome(result));
    REQUIRE_FALSE(result);
    CHECK(result.error().message == "schema validation failed:\n  - path 'cluster/server/node/0' names a container, which carries no value of its own");
}

TEST_CASE("a scalar on an ordinal collection inside a collection merged by key is refused", "[schema][structural]")
{
    const std::string hop = "cluster/server/route/hop";
    for(const load_options &options : {select_a, select_none})
    {
        CAPTURE(options.selection.value_or(""));
        check_unaddressed(load_beside_a({{"cluster/server/b/route/id", "r"}, {"cluster/server/b/route/hop", "x"}}, options), "cluster/server/b/route/hop", hop);
        check_unaddressed(load_beside_a({{"cluster/server/b/route[0]/id", "r"}, {"cluster/server/b/route[0]/hop", "x"}}, options), "cluster/server/b/route[0]/hop", hop);
        check_container(load_beside_a({{"cluster/server/b/route[0]/id", "r"}, {"cluster/server/b/route[0]/hop[0]", "x"}}, options), "cluster/server/b/route[0]/hop[0]");
    }
}

TEST_CASE("a scalar in a route that a higher layer replaces is refused", "[schema][structural]")
{
    const values      route{{"cluster/server/route[0]/id", "r"}};
    const load_result result = load_config(servers_with_routes(merge_mode::replace_by_key),
                                           source_stack{runtime_source({{"cluster/server/route[0]/id", "r"}, {"cluster/server/route[0]/hop", "x"}}), runtime_source(route)});
    check_unaddressed(result, "cluster/server/route[0]/hop", "cluster/server/route/hop");
}

TEST_CASE("a declared value beside every refused scalar still loads", "[schema][structural]")
{
    const load_result result = load_values(servers_with_routes(), {{"cluster/server/a/node[0]/port", "1"}, {"cluster/server/a/route[0]/id", "r"}, {"cluster/server/a/route[0]/hop[0]/port", "2"}});
    CHECK(outcome(result) == "loaded cluster/server/node[0]/port=1 cluster/server/route[0]/hop[0]/port=2 cluster/server/route[0]/id=r");
}
