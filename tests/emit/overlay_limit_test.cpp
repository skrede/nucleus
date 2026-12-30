#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/env/env_source.h"
#include "nucleus/env/env_emitter.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/argv_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <string>
#include <vector>
#include <sstream>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

enum class flat_format
{
    argv,
    env,
};

using values = std::vector<std::pair<std::string, std::string>>;

// cluster / {node[] / {label, port, user, tag[]}, server (keyed by name) / node[] / {label, user, id}, route[] / {id, hop}}, each user unique
config_space cluster_space(merge_mode routes = merge_mode::replace_by_key, bool identified_nodes = false)
{
    const anchor         cluster = anchor::keyspace("cluster");
    const anchor         node    = anchor::keyspace("cluster/node");
    const anchor         route   = anchor::keyspace("cluster/route");
    const anchor         server  = anchor::keyspace("cluster/server");
    const anchor         inner   = anchor::keyspace("cluster/server/node");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), repeated_element("node", cluster), element("label", node), element("port", node), unique_element("user", node), repeated_element("tag", node),
                                      element("server", cluster), primary_key_element("name", server), repeated_element("node", server), element("label", inner), unique_element("user", inner), element("id", inner),
                                      merging(repeated_element("route", cluster), routes), element("id", route), element("hop", route)})
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_identity_group(identity_group("routes", cluster).members({"route"}).field("id")));
    if(identified_nodes)
        REQUIRE(builder.register_identity_group(identity_group("nodes", server).members({"node"}).field("id")));
    return builder_result_test::built(builder);
}

source_handle layer(values content)
{
    for(auto &[path, value] : content)
        path.insert(0, "cluster/");
    return source_handle(runtime_source(std::move(content)));
}

load_result loaded(const config_space &space, const std::vector<values> &layers, const load_options &options)
{
    source_stack stack;
    for(const values &content : layers)
        stack.push_back(layer(content));
    return load_config(space, stack, options);
}

source_handle artifact_of(flat_format format, const config &from, const config_space &space)
{
    const auto rendered = format == flat_format::argv ? argv::render_document(from) : env::render_document(from);
    REQUIRE(rendered);
    std::vector<std::string> flags;
    env_source               variables;
    std::istringstream       input(*rendered);
    for(std::string line; std::getline(input, line);)
    {
        variables.set(line.substr(0, line.find('=')), line.substr(line.find('=') + 1));
        flags.push_back(std::move(line));
    }
    if(format == flat_format::env)
        return source_handle(std::move(variables));
    argv_source source(std::move(flags));
    source.recognize_with(recognizer_of(space));
    return source_handle(std::move(source));
}

// The artifact of what `layers` load, over the first of them.
load_result replayed(flat_format format, const config_space &space, const std::vector<values> &layers, const load_options &options = {})
{
    const load_result original = loaded(space, layers, options);
    INFO(outcome_with_reason(original));
    REQUIRE(original);
    return load_config(space, source_stack(layer(layers.front()), artifact_of(format, *original, space)), options);
}

void check_exact(flat_format format, const config_space &space, const std::vector<values> &layers, const std::string &result, const load_options &options = {})
{
    CHECK(outcome_with_reason(loaded(space, layers, options)) == result);
    CHECK(outcome_with_reason(replayed(format, space, layers, options)) == result);
}

void check_refused(const load_result &result, errc code, const std::string &reason)
{
    INFO(outcome_with_reason(result));
    REQUIRE_FALSE(result);
    CHECK(result.error().code == code);
    CHECK(result.error().message.find(reason) != std::string::npos);
}

}

// docs/cli-grammar.md, "Flat replay and repeated anchors", lists the limits of a flat artifact over its base that these cases hold.
TEST_CASE("the flags of a replaced instance leave the fields of the base that it dropped", "[emit][argv][overlay]")
{
    const config_space space = cluster_space();
    const values       base{{"node[0]/label", "L"}, {"node[0]/port", "1"}};
    const values       label{{"node[0]/label", "N"}};
    const std::string  alone = "loaded cluster/node[0]/label=N";
    check_exact(flat_format::argv, space, {base, {{"node[0]/label", "N"}, {"node[0]/port", "2"}}}, alone + " cluster/node[0]/port=2");
    check_exact(flat_format::env, space, {base, label}, alone);
    CHECK(outcome_with_reason(replayed(flat_format::argv, space, {base, label})) == alone + " cluster/node[0]/port=1");
}

TEST_CASE("the flags of an instance that a layer above the base added are refused", "[emit][argv][overlay]")
{
    const config_space space = cluster_space();
    const values       added{{"node[1]/label", "N"}};
    const std::string  both = "loaded cluster/node[0]/label=L cluster/node[1]/label=N";
    check_exact(flat_format::argv, space, {{{"node[0]/label", "L"}, {"node[1]/label", "M"}}, added}, both);
    check_exact(flat_format::env, space, {{{"node[0]/label", "L"}}, added}, both);
    check_refused(replayed(flat_format::argv, space, {{{"node[0]/label", "L"}}, added}), errc::schema_violation, "argv ordinal 1 for 'cluster/node' is out of range");
}

TEST_CASE("the environment artifact of a container that closed up gains an instance", "[emit][env][overlay]")
{
    const config_space space = cluster_space();
    const load_options select_a{.selection = "a"};
    const std::string  first = "loaded cluster/server/name=a cluster/server/node[0]/label=L";
    check_exact(flat_format::env, space, {{{"server/a/name", "a"}, {"server/a/node[0]/label", "K"}}, {{"server/node[0]/label", "L"}}}, first, select_a);
    check_exact(flat_format::argv, space, {{{"server/a/name", "a"}, {"server/a/node[2]/label", "L"}}}, first, select_a);
    CHECK(outcome_with_reason(replayed(flat_format::env, space, {{{"server/a/name", "a"}, {"server/a/node[2]/label", "L"}}}, select_a)) == first + " cluster/server/node[1]/label=L");
}

TEST_CASE("the environment artifact of a container that closed up is refused where the gained instance repeats a unique value", "[emit][env][overlay]")
{
    const load_options select_a{.selection = "a"};
    const auto [field, reason] = GENERATE(std::pair<std::string, std::string>{"user", "unique field 'cluster/server/node/user' has duplicate value 'u'"},
                                          std::pair<std::string, std::string>{"id", "identifier 'id'='u' is not unique within the slice"});
    const config_space space   = cluster_space(merge_mode::replace_by_key, field == "id");
    const values       first{{"server/a/name", "a"}, {"server/a/node[0]/" + field, "u"}};
    const values       third{{"server/a/name", "a"}, {"server/a/node[2]/" + field, "u"}};
    const std::string  result = "loaded cluster/server/name=a cluster/server/node[0]/" + field + "=u";
    check_exact(flat_format::env, space, {first}, result, select_a);
    check_exact(flat_format::argv, space, {first}, result, select_a);
    check_exact(flat_format::argv, space, {third}, result, select_a);
    check_refused(replayed(flat_format::env, space, {third}, select_a), errc::schema_violation, reason);
}

TEST_CASE("the flags of a replaced instance are refused where a field that comes back repeats a unique value", "[emit][argv][overlay]")
{
    const config_space space = cluster_space();
    const values       base{{"node[0]/label", "L"}, {"node[0]/user", "u"}, {"node[1]/user", "v"}};
    const values       moved{{"node[0]/label", "N"}, {"node[1]/user", "u"}};
    const std::string  result = "loaded cluster/node[0]/label=N";
    check_exact(flat_format::argv, space, {base, {{"node[0]/label", "N"}, {"node[0]/user", "w"}, {"node[1]/user", "u"}}}, result + " cluster/node[0]/user=w cluster/node[1]/user=u");
    check_exact(flat_format::env, space, {base, moved}, result + " cluster/node[1]/user=u");
    check_refused(replayed(flat_format::argv, space, {base, moved}), errc::schema_violation, "unique field 'cluster/node/user' has duplicate value 'u'");
}

TEST_CASE("the environment artifact of a collection merged by union is refused over its own base", "[emit][env][overlay]")
{
    const values      base{{"route[0]/id", "x"}, {"route[0]/hop", "h"}};
    const std::string first = "loaded cluster/route[0]/hop=";
    check_exact(flat_format::env, cluster_space(), {base, {{"route[0]/id", "x"}, {"route[0]/hop", "i"}}}, first + "i cluster/route[0]/id=x");
    check_exact(flat_format::env, cluster_space(), {base}, first + "h cluster/route[0]/id=x");
    check_exact(flat_format::argv, cluster_space(merge_mode::unite), {base}, first + "h cluster/route[0]/id=x");
    check_refused(replayed(flat_format::env, cluster_space(merge_mode::unite), {base}), errc::layering_violation,
                  "keyed collection 'cluster/route': identifier 'id'='x' is introduced at two layers ('stack[0]' and 'stack[1]')");
}

TEST_CASE("a list that a layer above the base shortened replays as it loaded", "[emit][argv][env][overlay]")
{
    const config_space space = cluster_space();
    const values       longer{{"node[0]/label", "L"}, {"node[0]/tag[0]", "x"}, {"node[0]/tag[1]", "y"}, {"node[0]/tag[2]", "z"}};
    for(const flat_format format : {flat_format::argv, flat_format::env})
        check_exact(format, space, {longer, {{"node[0]/tag[0]", "n"}}}, "loaded cluster/node[0]/label=L cluster/node[0]/tag[0]=n");
}
