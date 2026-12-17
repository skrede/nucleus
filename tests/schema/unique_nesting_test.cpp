#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

config_space_builder builder_with(const std::vector<schema_element> &elements)
{
    config_space_builder builder;
    for(const schema_element &each : elements)
        REQUIRE(builder.register_element(each));
    return builder;
}

config_space routes_within_nodes()
{
    return sealed_space({repeated_element("node", anchor::root()),
                         repeated_element("route", anchor::keyspace("node")),
                         element("endpoint", anchor::keyspace("node/route")),
                         unique_element("port", anchor::keyspace("node/route/endpoint"))});
}

void check_names(const std::string &message, const std::vector<std::string> &paths)
{
    for(const std::string &path : paths)
    {
        CAPTURE(message, path);
        CHECK(message.find("'" + path + "'") != std::string::npos);
    }
}

void check_shared_value_refused(const config_space &space, const std::string &first, const std::string &second)
{
    const load_result result = load_values(space, {{first, "80"}, {second, "80"}});
    INFO(outcome(result));
    REQUIRE_FALSE(result);
    CHECK(result.error().code == errc::schema_violation);
    check_names(result.error().message, {first, second});
}

void check_build_refused(config_space_builder &builder, const std::string &path)
{
    const auto result = builder.build();
    REQUIRE_FALSE(result);
    CHECK(result.error().code == errc::rejected_registration);
    check_names(result.error().message, {path});
}

}

TEST_CASE("a unique field two plain levels below a repeated container is compared", "[schema][unique]")
{
    const config_space space = sealed_space({repeated_element("node", anchor::root()),
                                             element("endpoint", anchor::keyspace("node")),
                                             element("bind", anchor::keyspace("node/endpoint")),
                                             unique_element("port", anchor::keyspace("node/endpoint/bind"))});
    check_shared_value_refused(space, "node[0]/endpoint/bind/port", "node[1]/endpoint/bind/port");
}

TEST_CASE("a unique field below a plain level is compared within one outer instance", "[schema][unique]")
{
    const config_space space = routes_within_nodes();
    check_shared_value_refused(space, "node[0]/route[0]/endpoint/port", "node[0]/route[1]/endpoint/port");
    CHECK(outcome(load_values(space, {{"node[0]/route[0]/endpoint/port", "80"}, {"node[1]/route[0]/endpoint/port", "80"}})) == "loaded node[0]/route[0]/endpoint/port=80 node[1]/route[0]/endpoint/port=80");
}

TEST_CASE("a unique field that nothing multiplies is refused at build", "[schema][unique]")
{
    SECTION("at the root")
    {
        config_space_builder builder = builder_with({unique_element("port", anchor::root())});
        check_build_refused(builder, "port");
        REQUIRE(builder.register_element(primary_key_element("name", anchor::root())));
        CHECK(builder.build());
    }

    SECTION("in a plain container")
    {
        config_space_builder builder = builder_with({element("server", anchor::root()), unique_element("port", anchor::keyspace("server"))});
        check_build_refused(builder, "server/port");
        REQUIRE(builder.register_element(primary_key_element("name", anchor::keyspace("server"))));
        CHECK(builder.build());
    }

    SECTION("beside a repeated and a keyed container")
    {
        config_space_builder builder = builder_with({element("cluster", anchor::root()),
                                                     element("server", anchor::keyspace("cluster")),
                                                     primary_key_element("name", anchor::keyspace("cluster/server")),
                                                     repeated_element("node", anchor::keyspace("cluster")),
                                                     unique_element("region", anchor::keyspace("cluster"))});
        check_build_refused(builder, "cluster/region");
    }
}

TEST_CASE("a unique field below a multiplied container is accepted at build", "[schema][unique]")
{
    CHECK(builder_with({primary_key_element("name", anchor::root()), element("auth", anchor::root()), unique_element("user", anchor::keyspace("auth"))}).build());
    CHECK(builder_with({repeated_element("node", anchor::root()), element("auth", anchor::keyspace("node")), unique_element("user", anchor::keyspace("node/auth"))}).build());
}
