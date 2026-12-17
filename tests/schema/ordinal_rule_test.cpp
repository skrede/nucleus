#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/env/env_source.h"

#include "nucleus/argv/argv_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/constraint_group.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

const load_options select_a{.selection = "a"};

config_space servers()
{
    const anchor below_server = anchor::keyspace("cluster/server");
    return sealed_space({element("cluster", anchor::root()),
                         element("server", anchor::keyspace("cluster")),
                         primary_key_element("name", below_server),
                         unique_element("port", below_server),
                         element("prof", below_server),
                         unique_element("u", anchor::keyspace("cluster/server/prof")),
                         repeated_element("tag", below_server),
                         repeated_element("node", below_server),
                         element("port", anchor::keyspace("cluster/server/node"))});
}

config_space one_credential()
{
    config_space_builder builder;
    REQUIRE(builder.register_element(element("srv", anchor::root())));
    REQUIRE(builder.register_element(element("auth", anchor::keyspace("srv"))));
    REQUIRE(builder.register_element(element("token", anchor::keyspace("srv/auth"))));
    REQUIRE(builder.register_element(element("cert", anchor::keyspace("srv/auth"))));
    REQUIRE(builder.register_constraint_group(exclusion_group("credentials", anchor::keyspace("srv/auth")).members({"token", "cert"}).exactly(1)));
    return builder_result_test::built(builder);
}

config_space declared_by_path(const std::string &path, const std::vector<schema_element> &elements = {})
{
    config_space_builder builder;
    REQUIRE(builder.register_schema(path));
    for(const schema_element &each : elements)
        REQUIRE(builder.register_element(each));
    return builder_result_test::built(builder);
}

std::string indexed(const std::string &path, const std::string &element)
{
    return "\n  - path '" + path + "' indexes '" + element + "', which the schema does not declare repeated";
}

void check_refused(const load_result &result, const std::string &lines)
{
    INFO(outcome(result));
    CHECK_FALSE(result);
    if(result)
        return;
    CHECK(result.error().code == errc::schema_violation);
    CHECK(result.error().message == "schema validation failed:" + lines);
}

}

TEST_CASE("an ordinal on the key field is refused from every source", "[schema][ordinal]")
{
    const config_space space = servers();
    const std::string  path  = "cluster/server/a/name[0]";
    const std::string  line  = indexed(path, "cluster/server/name");
    for(const std::string key : {"b/c", "port", "x", "a"})
    {
        CAPTURE(key);
        check_refused(load_values(space, {{path, key}}, select_a), line);
        check_refused(load_config(space, source_stack{runtime_source({{"cluster/server/a/port", "1"}}), env_source({{path, key}})}, select_a), line);
        check_refused(load_config(space, source_stack{argv_source({"--cluster-server-a-name[0]=" + key})}, select_a), line);
    }
}

TEST_CASE("an ordinal does not hide a unique field from the other instances", "[schema][ordinal]")
{
    check_refused(load_values(servers(), {{"cluster/server/a/prof[0]/u", "80"}, {"cluster/server/b/prof/u", "80"}}, select_a),
                  indexed("cluster/server/a/prof[0]/u", "cluster/server/prof"));
    check_refused(load_values(servers(), {{"cluster/server/a/port[0]", "80"}, {"cluster/server/b/port", "80"}}, select_a),
                  indexed("cluster/server/a/port[0]", "cluster/server/port"));
}

TEST_CASE("an ordinal above the keyed container does not hide an instance", "[schema][ordinal]")
{
    check_refused(load_values(servers(), {{"cluster/server/a/port", "1"}, {"cluster[0]/server/b/port", "9"}}, select_a),
                  indexed("cluster[0]/server/b/port", "cluster"));
    check_refused(load_values(servers(), {{"cluster[0]/server/a/port", "1"}, {"cluster[0]/server/b/prof/u", "x"}}),
                  indexed("cluster[0]/server/a/port", "cluster") + indexed("cluster[0]/server/b/prof/u", "cluster"));
}

TEST_CASE("an undeclared path with an ordinal is reported as undeclared", "[schema][ordinal]")
{
    check_refused(load_values(servers(), {{"cluster/server/a/name[0]/x", "1"}}),
                  "\n  - path 'cluster/server/a/name[0]/x' is not declared by the schema (did you mean 'cluster/server/name'?)");
}

TEST_CASE("ordinals do not split the members of a group", "[schema][ordinal]")
{
    check_refused(load_values(one_credential(), {{"srv/auth[0]/token", "t"}, {"srv/auth[1]/cert", "c"}}),
                  indexed("srv/auth[0]/token", "srv/auth") + indexed("srv/auth[1]/cert", "srv/auth"));
    check_refused(load_values(one_credential(), {{"srv[0]/auth/token", "t"}, {"srv[1]/auth/cert", "c"}}),
                  indexed("srv[0]/auth/token", "srv") + indexed("srv[1]/auth/cert", "srv"));
    check_refused(load_values(one_credential(), {{"srv/auth/token[0]", "t"}}), indexed("srv/auth/token[0]", "srv/auth/token"));
}

TEST_CASE("an ordinal stands on a repeated element beneath an instance", "[schema][ordinal]")
{
    CHECK(outcome(load_values(servers(), {{"cluster/server/a/tag[0]", "t"}, {"cluster/server/a/node[0]/port", "1"}}, select_a)) ==
          "loaded cluster/server/node[0]/port=1 cluster/server/tag[0]=t");
}

TEST_CASE("a path declared without an element takes an ordinal once its element repeats", "[schema][ordinal]")
{
    check_refused(load_values(declared_by_path("tags"), {{"tags[0]", "a"}, {"tags[1]", "b"}}), indexed("tags[0]", "tags") + indexed("tags[1]", "tags"));
    CHECK(outcome(load_values(sealed_space({repeated_element("tags", anchor::root())}), {{"tags[0]", "a"}, {"tags[1]", "b"}})) == "loaded tags[0]=a tags[1]=b");

    const std::vector<std::pair<std::string, std::string>> ports{{"cluster/node[0]/port", "1"}, {"cluster/node[1]/port", "2"}};
    check_refused(load_values(declared_by_path("cluster/node/port"), ports), indexed("cluster/node[0]/port", "cluster/node") + indexed("cluster/node[1]/port", "cluster/node"));
    CHECK(outcome(load_values(declared_by_path("cluster/node/port", {repeated_element("node", anchor::keyspace("cluster"))}), ports)) ==
          "loaded cluster/node[0]/port=1 cluster/node[1]/port=2");
}

TEST_CASE("a space that declares nothing keeps its ordinals", "[schema][ordinal]")
{
    CHECK(outcome(load_values(sealed_space({}), {{"cluster[0]/server/name[0]", "b/c"}, {"tags[1]", "t"}})) == "loaded cluster[0]/server/name[0]=b/c tags[1]=t");
}
