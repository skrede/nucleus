#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/env/env_source.h"
#include "nucleus/env/env_emitter.h"

#include "nucleus/argv/argv_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/constraint_group.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <sstream>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using values = std::vector<std::pair<std::string, std::string>>;

const load_options select_a{.selection = "a"};

config_space servers()
{
    const anchor below_server = anchor::keyspace("cluster/server");
    const anchor below_auth   = anchor::keyspace("cluster/server/auth");

    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")),
                                      primary_key_element("name", below_server), unique_element("port", below_server), element("host", below_server),
                                      element("auth", below_server), element("token", below_auth), element("cert", below_auth), repeated_element("tag", below_server)})
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_constraint_group(exclusion_group("credentials", below_auth).members({"token", "cert"}).at_most(1)));
    return builder_result_test::built(builder);
}

load_result load_layers(const config_space &space, values lower, values upper, const load_options &options = {})
{
    return load_config(space, source_stack{runtime_source(std::move(lower)), runtime_source(std::move(upper))}, options);
}

std::string by_ordinal(const std::string &path, const std::string &first)
{
    return "\n  - path '" + path + "' names an instance of 'cluster/server' by ordinal, and '" + first + "' names one by its key: a load names them all one way";
}

std::string by_key(const std::string &path, const std::string &first)
{
    return "\n  - path '" + path + "' names an instance of 'cluster/server' by its key, and '" + first + "' names one by ordinal: a load names them all one way";
}

std::string both_ways(const std::string &path)
{
    return "\n  - path '" + path + "' names an instance of 'cluster/server' by its key and by ordinal";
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

values lines_of(const std::string &document)
{
    values             entries;
    std::istringstream text(document);
    for(std::string line; std::getline(text, line);)
        entries.emplace_back(line.substr(0, line.find('=')), line.substr(line.find('=') + 1));
    return entries;
}

}

TEST_CASE("a path that names an instance both ways is refused", "[schema][ordinal]")
{
    check_refused(load_values(servers(), {{"cluster/server/a/port", "1"}, {"cluster/server[0]/b/port", "9"}}, select_a), both_ways("cluster/server[0]/b/port"));
    check_refused(load_values(servers(), {{"cluster/server[0]/b/name", "${rel:port}"}}), both_ways("cluster/server[0]/b/name"));
    check_refused(load_values(servers(), {{"cluster/server[0]/b/port", "9"}, {"cluster/server/a/port", "1"}}, select_a), both_ways("cluster/server[0]/b/port"));
}

TEST_CASE("an indexed instance beside a keyed one is refused", "[schema][ordinal]")
{
    const std::string path = "cluster/server[0]/auth/token";
    check_refused(load_values(servers(), {{"cluster/server/a/port", "1"}, {path, "x"}}, select_a), by_ordinal(path, "cluster/server/a/port"));
    check_refused(load_layers(servers(), {{"cluster/server/a/port", "1"}}, {{path, "x"}}, select_a), by_ordinal(path, "cluster/server/a/port"));
    check_refused(load_values(servers(), {{path, "x"}, {"cluster/server/a/port", "1"}}), by_key("cluster/server/a/port", path));
}

TEST_CASE("the key field names an instance by its key", "[schema][ordinal]")
{
    const config_space space = servers();
    const std::string  name  = "cluster/server/name";
    const std::string  path  = "cluster/server[0]/auth/cert";
    check_refused(load_values(space, {{name, "a"}, {"cluster/server/auth/token", "t"}, {path, "c"}}), by_ordinal(path, name));
    check_refused(load_values(space, {{"cluster/server/auth/token", "t"}, {path, "c"}, {name, "a"}}), by_key(name, path));
    check_refused(load_config(space, source_stack{argv_source({"--cluster-server-name=a"}), runtime_source({{path, "c"}})}), by_ordinal(path, name));
    check_refused(load_config(space, source_stack{runtime_source({{path, "c"}}), argv_source({"--cluster-server-name=a"})}), by_key(name, path));
    CHECK(outcome(load_values(space, {{name, "a"}, {"cluster/server/host", "h"}, {"cluster/server/a/port", "1"}})) ==
          "loaded cluster/server/host=h cluster/server/name=a cluster/server/port=1");
}

TEST_CASE("a key at the root has no container that could take an ordinal", "[schema][ordinal]")
{
    const config_space space = sealed_space({primary_key_element("name", anchor::root()), repeated_element("node", anchor::root()), element("port", anchor::keyspace("node"))});
    CHECK(outcome(load_values(space, {{"name", "a"}, {"node[0]/port", "1"}})) == "loaded name=a node[0]/port=1");
    CHECK(outcome(load_values(space, {{"name", "a"}, {"[0]/name", "b"}})) == "malformed_source");
    check_refused(load_values(space, {{"a/name[0]", "b/c"}}), "\n  - path 'a/name[0]' indexes 'name', which the schema does not declare repeated");
}

TEST_CASE("a load reports only the paths that name an instance the other way", "[schema][ordinal]")
{
    check_refused(load_values(servers(), {{"cluster/server/a/host", "h"}, {"cluster/server[0]/host", "i"}, {"cluster/server/b/host", "j"}, {"cluster/server[1]/host", "k"}, {"cluster/server/host", "l"}, {"cluster/server/tag[0]", "t"}, {"cluster/server[2]/host", "m"}}),
                  by_ordinal("cluster/server[0]/host", "cluster/server/a/host") +
                          by_ordinal("cluster/server[1]/host", "cluster/server/a/host") +
                          by_ordinal("cluster/server[2]/host", "cluster/server/a/host"));
}

TEST_CASE("a refused path does not decide how a load names its instances", "[schema][ordinal]")
{
    check_refused(load_values(servers(), {{"cluster/server/a/prot", "1"}, {"cluster/server[0]/b/port", "2"}, {"cluster/server[0]/port", "3"}}),
                  "\n  - path 'cluster/server/a/prot' is not declared by the schema (did you mean 'cluster/server/port'?)" + both_ways("cluster/server[0]/b/port"));
    const config_space space = servers();
    CHECK(outcome(load_values(space, {{"cluster/server/a/port", "1"}})) == "loaded cluster/server/port=1");
    CHECK(outcome(load_values(space, {{"cluster/server[0]/port", "1"}})) == "loaded cluster/server[0]/port=1");
}

TEST_CASE("instances named by ordinal load as written and again from the env document", "[schema][ordinal]")
{
    const config_space space    = servers();
    const std::string  expected = "loaded cluster/server[0]/name=web cluster/server[0]/port=443 cluster/server[1]/name=api";
    const load_result  loaded   = load_values(space, {{"cluster/server[0]/name", "web"}, {"cluster/server[0]/port", "443"}, {"cluster/server[1]/name", "api"}});
    REQUIRE(outcome(loaded) == expected);
    const auto document = env::render_document(*loaded);
    REQUIRE(document);
    CHECK(outcome(load_config(space, source_stack{runtime_source(), env_source(lines_of(*document))})) == expected);
    CHECK(outcome(load_layers(space, {{"cluster/server[0]/port", "1"}}, {{"cluster/server[0]/port", "2"}})) == "loaded cluster/server[0]/port=2");
    CHECK(outcome(load_values(space, {{"cluster/server/host", "h"}, {"cluster/server[0]/port", "9"}})) == "loaded cluster/server[0]/host=h cluster/server[0]/port=9");
}

TEST_CASE("instances named by ordinal are held to the key rule and to unique", "[schema][ordinal]")
{
    check_refused(load_values(servers(), {{"cluster/server[0]/name", "b/c"}}), "\n  - primary-key value 'b/c' in container 'cluster/server' holds the path separator '/'");
    check_refused(load_values(servers(), {{"cluster/server[0]/port", "1"}, {"cluster/server[1]/port", "1"}}),
                  "\n  - unique field 'cluster/server/port' has duplicate value '1' across sibling instances 'cluster/server[0]/port', 'cluster/server[1]/port'");
}
