#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"
#include "nucleus/schema/constraint_group.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <functional>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using values = std::vector<std::pair<std::string, std::string>>;
using extras = std::function<void(config_space_builder &)>;

const anchor below_server = anchor::keyspace("cluster/server");
const anchor below_node   = anchor::keyspace("cluster/server/node");
const anchor below_auth   = anchor::keyspace("cluster/server/auth");

// cluster / server / {host, port, auth / {token, cert}, node[] / {host, port, profile / user}, route[] / id}
config_space servers(bool keyed, const extras &extra)
{
    config_space_builder builder;
    REQUIRE(builder.register_element(element("cluster", anchor::root())));
    REQUIRE(builder.register_element(keyed ? element("server", anchor::keyspace("cluster")) : repeated_element("server", anchor::keyspace("cluster"))));
    if(keyed)
        REQUIRE(builder.register_element(primary_key_element("name", below_server)));
    for(const schema_element &each : {element("host", below_server), element("auth", below_server), element("token", below_auth), element("cert", below_auth),
                                      repeated_element("node", below_server), element("host", below_node), element("profile", below_node), repeated_element("route", below_server),
                                      element("id", anchor::keyspace("cluster/server/route")), element("region", anchor::keyspace("cluster"))})
        REQUIRE(builder.register_element(each));
    extra(builder);
    return builder_result_test::built(builder);
}

extras with(const schema_element &each)
{
    return [each](config_space_builder &builder)
    { REQUIRE(builder.register_element(each)); };
}

void credentials(config_space_builder &builder)
{
    REQUIRE(builder.register_constraint_group(exclusion_group("credentials", below_auth).members({"token", "cert"}).exactly(1)));
}

void route_ids(config_space_builder &builder)
{
    REQUIRE(builder.register_identity_group(identity_group("routes", below_server).members({"route"}).field("id")));
}

values at(const std::string &instance, const values &content)
{
    values entries;
    for(const auto &[path, text] : content)
        entries.emplace_back("cluster/server" + instance + "/" + path, text);
    return entries;
}

values both(values first, const values &second)
{
    first.insert(first.end(), second.begin(), second.end());
    return first;
}

bool loads_selecting(const config_space &space, const values &entries, const std::string &name)
{
    load_options options;
    options.selection = name;
    return load_values(space, entries, options).has_value();
}

// Two instances named by ordinal and by key and under a repeated container; a keyed load is admitted when either can be selected.
void check_same_verdict(const extras &extra, const values &first, const values &second, bool loads)
{
    const config_space keyed   = servers(true, extra);
    const values       by_key  = both(at("/a", first), at("/b", second));
    const values       indexed = both(at("[0]", first), at("[1]", second));
    CAPTURE(indexed);
    CHECK((loads_selecting(keyed, by_key, "a") && loads_selecting(keyed, by_key, "b")) == loads);
    CHECK(outcome(load_values(servers(false, extra), indexed)).starts_with("loaded") == loads);
    CHECK(outcome(load_values(keyed, indexed)).starts_with("loaded") == loads);
}

void check_refused(const load_result &result, const std::string &reason)
{
    INFO(outcome(result));
    REQUIRE_FALSE(result);
    CHECK(result.error().code == errc::schema_violation);
    CHECK(result.error().message == "schema validation failed:\n  - " + reason);
}

}

TEST_CASE("a required field is checked on every instance however it is named", "[schema][indexed_instance]")
{
    const extras port = with(required_element("port", below_server));
    check_same_verdict(port, {{"port", "1"}}, {{"port", "2"}}, true);
    check_same_verdict(port, {{"port", "1"}}, {{"host", "h"}}, false);
    check_same_verdict(with(required_element("user", below_auth)), {{"auth/user", "u"}}, {{"auth/token", "t"}}, false);
    check_same_verdict(with(required_element("port", below_node)), {{"node[0]/port", "1"}}, {{"node[0]/host", "h"}}, false);
    check_same_verdict(with(required_element("port", below_node)), {{"node[0]/port", "1"}}, {{"host", "h"}}, true);

    const config_space keyed = servers(true, port);
    check_refused(load_values(keyed, {{"cluster/server[0]/port", "1"}, {"cluster/server[1]/host", "h"}}), "required field 'cluster/server[1]/port' is missing");
    check_refused(load_values(keyed, {{"cluster/region", "eu"}}), "required field 'cluster/server/port' is missing");
}

TEST_CASE("a unique field of a nested instance is compared within one instance however it is named", "[schema][indexed_instance]")
{
    for(const anchor &holder : {below_node, anchor::keyspace("cluster/server/node/profile")})
    {
        const extras      user = with(unique_element("user", holder));
        const std::string rest = holder.under().relative_to(below_node.under()).empty() ? "/user" : "/profile/user";
        check_same_verdict(user, {{"node[0]" + rest, "u"}}, {{"node[0]" + rest, "u"}}, true);
        check_same_verdict(user, {{"node[0]" + rest, "u"}, {"node[1]" + rest, "u"}}, {{"host", "h"}}, false);
    }
    check_same_verdict(with(unique_element("port", below_server)), {{"port", "1"}}, {{"port", "1"}}, false);
}

TEST_CASE("an identifier is compared within one instance however it is named", "[schema][indexed_instance]")
{
    check_same_verdict(route_ids, {{"route[0]/id", "r"}}, {{"route[0]/id", "r"}}, true);
    check_same_verdict(route_ids, {{"route[0]/id", "r"}, {"route[1]/id", "r"}}, {{"host", "h"}}, false);
}

TEST_CASE("a minimum is checked on every instance however it is named", "[schema][indexed_instance]")
{
    check_same_verdict(credentials, {{"auth/token", "t"}}, {{"auth/cert", "c"}}, true);
    check_same_verdict(credentials, {{"auth/token", "t"}}, {{"host", "h"}}, false);
    check_same_verdict(credentials, {{"auth/token", "t"}}, {{"auth/token", "t"}, {"auth/cert", "c"}}, false);
}

TEST_CASE("a reference finds an identifier in its own instance named by ordinal", "[schema][indexed_instance]")
{
    const config_space space  = servers(true, [](config_space_builder &builder)
                                        {
        route_ids(builder);
        REQUIRE(builder.register_element(keyref_element("via", below_server, "routes")));
        REQUIRE(builder.register_element(keyref_element("main", anchor::keyspace("cluster"), "routes"))); });
    const values       routes = {{"cluster/server[0]/route[0]/id", "r"}, {"cluster/server[1]/route[0]/id", "r"}};
    CHECK(load_values(space, both(routes, {{"cluster/server[0]/via", "r"}})));
    check_refused(load_values(space, both(routes, {{"cluster/main", "r"}})), "keyref 'cluster/main'='r' matches 2 targets in namespace 'routes' within qualified scope '<unbound>'");
}

TEST_CASE("two instances named by ordinal do not share a primary-key value", "[schema][indexed_instance]")
{
    const config_space space = servers(true, [](config_space_builder &) {});
    check_refused(load_values(space, {{"cluster/server[0]/name", "a"}, {"cluster/server[1]/name", "a"}}),
                  "unique field 'cluster/server/name' has duplicate value 'a' across sibling instances 'cluster/server[0]/name', 'cluster/server[1]/name'");
    CHECK(outcome(load_values(space, {{"cluster/server[0]/name", "a"}, {"cluster/server[1]/name", "b"}})) == "loaded cluster/server[0]/name=a cluster/server[1]/name=b");
}
