#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"
#include "nucleus/strain_scope.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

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
const std::string  suggests_port = " (did you mean 'cluster/server/port'?)";

config_space servers()
{
    const anchor below_server = anchor::keyspace("cluster/server");
    return sealed_space({element("cluster", anchor::root()),
                         element("server", anchor::keyspace("cluster")),
                         primary_key_element("name", below_server),
                         element("port", below_server),
                         enum_element("mode", below_server, {"on", "off"}),
                         element("auth", below_server),
                         element("user", anchor::keyspace("cluster/server/auth")),
                         repeated_element("tag", below_server),
                         repeated_element("node", below_server),
                         element("port", anchor::keyspace("cluster/server/node"))});
}

config_space keyed_root()
{
    return sealed_space({primary_key_element("name", anchor::root()), element("port", anchor::root())});
}

load_result load_layers(const config_space &space, values lower, values upper, const load_options &options = {})
{
    return load_config(space, source_stack{runtime_source(std::move(lower)), runtime_source(std::move(upper))}, options);
}

std::string refusal(const load_result &result, errc code = errc::schema_violation)
{
    INFO(outcome(result));
    REQUIRE_FALSE(result);
    CHECK(result.error().code == code);
    return result.error().message;
}

std::string undeclared(const std::string &path, const std::string &suggestion = suggests_port)
{
    return "\n  - path '" + path + "' is not declared by the schema" + suggestion;
}

std::string report(const std::string &lines)
{
    return "schema validation failed:" + lines;
}

std::string suggested(const std::string &message)
{
    const std::string lead  = "did you mean '";
    const std::size_t start = message.find(lead);
    REQUIRE(start != std::string::npos);
    return message.substr(start + lead.size(), message.find("'?)") - start - lead.size());
}

}

TEST_CASE("an undeclared path is refused in an instance that is not selected", "[schema][admission]")
{
    CHECK(refusal(load_values(servers(), {{"cluster/server/a/port", "1"}, {"cluster/server/b/prot", "1"}}, select_a)) == report(undeclared("cluster/server/b/prot")));
    CHECK(refusal(load_values(servers(), {{"cluster/server/a/prot", "1"}})) == report(undeclared("cluster/server/a/prot")));
}

TEST_CASE("an undeclared path is refused in an instance that a higher layer replaces", "[schema][admission]")
{
    CHECK(refusal(load_layers(servers(), {{"cluster/server/node[0]/prot", "1"}}, {{"cluster/server/node[0]/port", "1"}})) ==
          report(undeclared("cluster/server/node[0]/prot", " (did you mean 'cluster/server/node/port'?)")));
}

TEST_CASE("an undeclared path is refused in content that the scope policy drops", "[schema][admission]")
{
    const load_options file_level{.selection = "a", .scope = strain_scope_policy::file_level};
    CHECK(outcome(load_layers(servers(), {{"cluster/server/a/port", "1"}}, {{"cluster/server/a/auth/user", "u"}}, file_level)) == "loaded cluster/server/port=1");
    CHECK(refusal(load_layers(servers(), {{"cluster/server/a/port", "1"}}, {{"cluster/server/a/auth/uesr", "u"}}, file_level)) ==
          report(undeclared("cluster/server/a/auth/uesr", " (did you mean 'cluster/server/auth/user'?)")));
}

TEST_CASE("an undeclared path is reported before a selection that matches nothing", "[schema][admission]")
{
    const load_options select_none{.selection = "none"};
    CHECK(refusal(load_values(servers(), {{"cluster/server/a/port", "1"}, {"cluster/server/b/prot", "1"}}, select_none)) == report(undeclared("cluster/server/b/prot")));
    refusal(load_values(servers(), {{"cluster/server/a/port", "1"}}, select_none), errc::invalid_selection);
}

TEST_CASE("an extra level beneath an instance key is refused although what follows it is declared", "[schema][admission]")
{
    CHECK(refusal(load_values(servers(), {{"cluster/server/a/b/port", "1"}})) == report(undeclared("cluster/server/a/b/port")));
    CHECK(refusal(load_values(servers(), {{"cluster/server/a/b/name", "a"}})) == report(undeclared("cluster/server/a/b/name", " (did you mean 'cluster/server/name'?)")));
    CHECK(refusal(load_values(servers(), {{"cluster/server/a/port", "1"}, {"cluster/server/b/c/port", "1"}}, select_a)) == report(undeclared("cluster/server/b/c/port")));
}

TEST_CASE("a path that stops at an instance key is refused", "[schema][admission]")
{
    CHECK(refusal(load_values(servers(), {{"cluster/server/prot", "x"}})) == report(undeclared("cluster/server/prot")));
    CHECK(refusal(load_values(keyed_root(), {{"prot", "1"}})) == report(undeclared("prot", " (did you mean 'port'?)")));
    CHECK(refusal(load_values(keyed_root(), {{"zzz", "1"}})).find("path 'zzz' is not declared by the schema") != std::string::npos);
}

TEST_CASE("every undeclared path of every source is reported in arrival order", "[schema][admission]")
{
    CHECK(refusal(load_layers(servers(), {{"cluster/server/b/prot", "1"}}, {{"cluster/server/a/prot", "1"}}, select_a)) ==
          report(undeclared("cluster/server/b/prot") + undeclared("cluster/server/a/prot")));
}

TEST_CASE("a suggestion never names a container", "[schema][admission]")
{
    const config_space space = servers();
    for(const std::string path : {"cluster/serve", "clustre", "cluster/server/a", "cluster/server/a/auht", "cluster/server/auth/0", "cluster/server/port/x"})
    {
        CAPTURE(path);
        const std::string nearest = suggested(refusal(load_values(space, {{path, "on"}})));
        CAPTURE(nearest);
        CHECK(load_values(space, {{nearest, "on"}}));
    }
}

TEST_CASE("an ordinal directly beneath a keyed container needs a repeated child", "[schema][admission]")
{
    CHECK(refusal(load_values(servers(), {{"cluster/server/port[0]", "1"}})) == report("\n  - path 'cluster/server/port[0]' indexes 'cluster/server/port', which the schema does not declare repeated"));
    CHECK(refusal(load_values(servers(), {{"cluster/server/name[0]", "a/b"}})).find("'cluster/server/name[0]' indexes") != std::string::npos);
    CHECK(refusal(load_values(servers(), {{"cluster/server/auth[0]/user", "u"}, {"cluster/server/a/port", "1"}}, select_a)).find("indexes 'cluster/server/auth'") != std::string::npos);
    CHECK(refusal(load_values(servers(), {{"cluster/server/x[0]/port", "1"}})) == report(undeclared("cluster/server/x[0]/port")));
    CHECK(outcome(load_values(servers(), {{"cluster/server/tag[0]", "t"}})) == "loaded cluster/server/tag[0]=t");
}

TEST_CASE("a path is judged before its value", "[schema][admission]")
{
    refusal(load_values(servers(), {{"cluster//port", "${none}"}}), errc::malformed_source);
    CHECK(refusal(load_values(servers(), {{"cluster/server/prot", "${none}"}})) == report(undeclared("cluster/server/prot")));
    refusal(load_values(servers(), {{"cluster/server/port", "${none}"}}), errc::unresolved_token);
}

TEST_CASE("an undeclared path is reported before a missing instance and a later malformed path", "[schema][admission]")
{
    CHECK(refusal(load_values(servers(), {{"cluster/server/node/prot", "1"}})) == report(undeclared("cluster/server/node/prot", " (did you mean 'cluster/server/node/port'?)")));
    CHECK(refusal(load_values(servers(), {{"cluster/server/prot", "1"}, {"cluster//port", "1"}})) == report(undeclared("cluster/server/prot")));
}

TEST_CASE("a value outside its allowed set loads in an instance that is not selected", "[schema][admission]")
{
    CHECK(outcome(load_values(servers(), {{"cluster/server/a/port", "1"}, {"cluster/server/b/mode", "maybe"}}, select_a)) == "loaded cluster/server/port=1");
    refusal(load_values(servers(), {{"cluster/server/a/mode", "maybe"}}));
}

TEST_CASE("a space without elements loads any path", "[schema][admission]")
{
    CHECK(outcome(load_values(sealed_space({}), {{"cluster/server", "1"}, {"zzz", "2"}})) == "loaded cluster/server=1 zzz=2");
}

TEST_CASE("a refused path leaves nothing behind for the next load", "[schema][admission]")
{
    const config_space space = servers();
    refusal(load_values(space, {{"cluster/server/b/prot", "1"}, {"cluster/server/b/port", "2"}}));
    CHECK(outcome(load_values(space, {{"cluster/server/a/port", "1"}})) == "loaded cluster/server/port=1");
}
