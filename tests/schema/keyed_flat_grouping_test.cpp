#include "known_failing/keyed/keyed_test_support.h"

#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/cli_surface.h"

#include "nucleus/env/env_source.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using flat_fields = std::vector<std::pair<std::string, std::string>>;

const std::vector<schema_element> address_fields{output_field("addr"), output_field("port")};

flat_fields under_endpoints(flat_fields fields)
{
    for(auto &[path, value] : fields)
        path.insert(0, "endpoints/");
    return fields;
}

load_result load_flat(flat_fields fields, merge_mode mode = merge_mode::unite)
{
    return load_values(keyed_space(mode, address_fields), under_endpoints(std::move(fields)));
}

void check_refused(const load_result &result, errc code, const std::vector<std::string> &fragments)
{
    CHECK_FALSE(result);
    if(result)
        return;
    CHECK(result.error().code == code);
    for(const std::string &fragment : fragments)
    {
        CAPTURE(result.error().message, fragment);
        CHECK(result.error().message.find(fragment) != std::string::npos);
    }
}

config_space nested_routes()
{
    config_space_builder builder;
    REQUIRE(builder.register_element(element("cluster", anchor::root())));
    REQUIRE(builder.register_element(repeated_element("node", anchor::keyspace("cluster"))));
    REQUIRE(builder.register_element(merging(repeated_element("route", anchor::keyspace("cluster/node")), merge_mode::unite)));
    REQUIRE(builder.register_element(element("name", anchor::keyspace("cluster/node/route"))));
    REQUIRE(builder.register_identity_group(identity_group("routes", anchor::keyspace("cluster/node")).members({"route"}).field("name")));
    return builder_result_test::built(builder);
}

}

TEST_CASE("a flat field before the identifier joins the one instance the layer names", "[keyed][flat]")
{
    const std::string expected = "loaded endpoints/output[0]/addr=1 endpoints/output[0]/name=a";
    CHECK(outcome(load_flat({{"output/addr", "1"}, {"output/name", "a"}})) == expected);
    const config_space space = keyed_space(merge_mode::unite, address_fields);
    source_stack       env{runtime_source(flat_fields{}), env_source({{"endpoints/output/addr", "1"}, {"endpoints/output/name", "a"}})};
    CHECK(outcome(load_config(space, env)) == expected);
    check_refused(load_flat({{"output/addr", "1"}}), errc::schema_violation, {"no 'name' identifier"});
}

TEST_CASE("a flat field before the first of several identifiers is refused", "[keyed][flat]")
{
    check_refused(load_flat({{"output/addr", "1"}, {"output/name", "a"}, {"output/name", "b"}}), errc::layering_violation,
                  {"'addr'", "endpoints/output", "before the first"});
}

TEST_CASE("a field given twice by explicit ordinal keeps the last value, as without a merge mode", "[keyed][flat]")
{
    const flat_fields fields{{"output[0]/name", "a"}, {"output[0]/addr", "1"}, {"output[0]/addr", "2"}};
    const load_result keyed = load_flat(fields);
    CHECK(outcome(keyed) == "loaded endpoints/output[0]/addr=2 endpoints/output[0]/name=a");
    const config_space control = builder_result_test::built(output_builder(merge_mode::replace_by_ordinal, address_fields));
    CHECK(outcome(load_values(control, under_endpoints(fields))) == outcome(keyed));
}

TEST_CASE("one layer addresses a keyed collection in one form", "[keyed][flat]")
{
    check_refused(load_flat({{"output[0]/name", "a"}, {"output[0]/addr", "1"}, {"output/name", "b"}}), errc::layering_violation,
                  {"endpoints/output", "one form"});
    check_refused(load_flat({{"output/name", "b"}, {"output[0]/name", "a"}}), errc::layering_violation, {"endpoints/output", "one form"});
}

TEST_CASE("different layers may address a keyed collection in different forms", "[keyed][flat]")
{
    const config_space space   = keyed_space(merge_mode::unite, address_fields);
    const flat_fields  indexed = under_endpoints({{"output[0]/name", "a"}, {"output[0]/addr", "1"}});
    const flat_fields  plain   = under_endpoints({{"output/name", "b"}, {"output/addr", "2"}});
    CHECK(outcome(load_config(space, source_stack{runtime_source(indexed), runtime_source(plain)})) ==
          "loaded endpoints/output[0]/addr=1 endpoints/output[0]/name=a endpoints/output[1]/addr=2 endpoints/output[1]/name=b");
    CHECK(outcome(load_config(space, source_stack{runtime_source(plain), runtime_source(indexed)})) ==
          "loaded endpoints/output[0]/addr=2 endpoints/output[0]/name=b endpoints/output[1]/addr=1 endpoints/output[1]/name=a");
}

TEST_CASE("an argv ordinal override beside plain flags patches the merged instance", "[keyed][flat][argv]")
{
    const config_space space = keyed_space(merge_mode::unite, address_fields);
    runtime_source     base(under_endpoints({{"output[0]/name", "a"}, {"output[0]/addr", "1"}}));
    argv_source        argv(std::vector<std::string>{"--endpoints-output-name=b", "--endpoints-output-addr=2", "--endpoints-output-0-addr=9"});
    argv.recognize_with(recognizer_of(space));
    CHECK(outcome(load_config(space, source_stack{std::move(base), std::move(argv)})) ==
          "loaded endpoints/output[0]/addr=9 endpoints/output[0]/name=a endpoints/output[1]/addr=2 endpoints/output[1]/name=b");
}

TEST_CASE("the same flat identifier twice in one layer opens two instances and is refused as a duplicate", "[keyed][flat]")
{
    for(const merge_mode mode : {merge_mode::unite, merge_mode::replace_by_key})
        check_refused(load_flat({{"output/name", "a"}, {"output/name", "a"}}, mode), errc::layering_violation, {"duplicated within layer"});
}

TEST_CASE("a keyed collection under two parents is grouped per parent", "[keyed][flat]")
{
    CHECK(outcome(load_values(nested_routes(), {{"cluster/node[0]/route/name", "a"}, {"cluster/node[1]/route/name", "b"}})) ==
          "loaded cluster/node[0]/route[0]/name=a cluster/node[1]/route[0]/name=b");
}

TEST_CASE("a field declared by path groups like a declared element", "[keyed][flat]")
{
    config_space_builder builder = output_builder(merge_mode::unite, {});
    key_by_name(builder);
    REQUIRE(builder.register_schema("endpoints/output/port"));
    const config_space space = builder_result_test::built(builder);
    CHECK(outcome(load_values(space, under_endpoints({{"output/name", "a"}, {"output/port", "1"}, {"output/name", "b"}, {"output/port", "2"}}))) ==
          "loaded endpoints/output[0]/name=a endpoints/output[0]/port=1 endpoints/output[1]/name=b endpoints/output[1]/port=2");
}

TEST_CASE("the plain and the explicit form load the same instances", "[keyed][flat]")
{
    const std::vector<std::pair<flat_fields, flat_fields>> forms{
            {{{"output/name", "a"}, {"output/addr", "1"}, {"output/name", "b"}, {"output/addr", "2"}, {"output/port", "3"}},
             {{"output[0]/name", "a"}, {"output[0]/addr", "1"}, {"output[1]/name", "b"}, {"output[1]/addr", "2"}, {"output[1]/port", "3"}}},
            {{{"output/addr", "1"}, {"output/name", "a"}}, {{"output[0]/addr", "1"}, {"output[0]/name", "a"}}},
            {{{"output/name", "a"}, {"output/port", "2"}, {"output/addr", "1"}, {"output/name", "b"}},
             {{"output[0]/name", "a"}, {"output[0]/port", "2"}, {"output[0]/addr", "1"}, {"output[1]/name", "b"}}},
    };
    for(const auto &[plain, indexed] : forms)
    {
        const load_result by_plain = load_flat(plain);
        const load_result by_index = load_flat(indexed);
        REQUIRE(by_plain);
        REQUIRE(by_index);
        CHECK(by_plain->keys() == by_index->keys());
        for(const std::string &path : by_plain->keys())
        {
            CAPTURE(path);
            CHECK(by_plain->get(path) == by_index->get(path));
        }
    }
}
