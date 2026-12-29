#include "support/builder_result_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/projection.h"
#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/schema_defined_nodes.h"

#include "nucleus/keyspace/canonical_path.h"

#include "nucleus/registry/registration.h"

#include "nucleus/query/schema_query_context.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <string>
#include <vector>

using namespace nucleus;

namespace {

std::vector<schema_element> keyed_server()
{
    return {element("cluster", anchor::root()),
            element("server", anchor::keyspace("cluster")),
            primary_key_element("name", anchor::keyspace("cluster/server")),
            element("port", anchor::keyspace("cluster/server")),
            repeated_element("route", anchor::keyspace("cluster/server")),
            element("port", anchor::keyspace("cluster/server/route"))};
}

schema_registry registry_of(const std::vector<schema_element> &elements)
{
    schema_registry registry;
    for(const schema_element &each : elements)
        REQUIRE(registry.attach(each));
    REQUIRE(registry.add(schema_spec{"cluster/server/meta"}, owner_token{}));
    return registry;
}

config_space space_of(const std::vector<schema_element> &elements)
{
    config_space_builder builder;
    for(const schema_element &each : elements)
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_schema("cluster/server/meta"));
    return builder_result_test::built(builder);
}

}

TEST_CASE("a projection built by hand canonicalizes the paths it names", "[schema][projection]")
{
    schema_projection projection;
    projection.set_key("cluster/server", "name");
    projection.set_repeated_container("cluster/server/route");

    CHECK(projection.canonical("cluster/server/a/name").declared == "cluster/server/name");
    CHECK(projection.canonical("cluster/server/name").declared == "cluster/server/name");
    CHECK(projection.canonical("cluster/server/a/route[1]").declared == "cluster/server/route");
    CHECK(projection.canonical("cluster/server/a/route[1]").unified == "cluster/server/route[1]");
    CHECK(projection.canonical("cluster/server/a").key == "a");
    CHECK(projection.canonical("cluster/server/a").ends_in_key);
}

TEST_CASE("a projection keyed at the root declares the key field", "[schema][projection]")
{
    schema_projection projection;
    projection.set_key("", "name");

    CHECK(projection.canonical("name").declared == "name");
    CHECK(projection.canonical("a/name").declared == "name");
}

TEST_CASE("the first key of a container stays the only one", "[schema][projection]")
{
    schema_projection projection;
    projection.set_key("cluster/server", "name");
    projection.set_key("cluster/server", "label");

    const std::string *key = projection.key_of("cluster/server");
    REQUIRE(key != nullptr);
    CHECK(*key == "name");
    CHECK(projection.canonical("cluster/server/label").ends_in_key);
}

TEST_CASE("declared nodes alone leave a projection empty", "[schema][projection]")
{
    schema_defined_nodes declared;
    declared.insert("cluster/server/port");
    schema_projection projection(declared);

    CHECK(projection.empty());
    CHECK(projection.size() == 0);

    projection.set_key("cluster/server", "name");
    CHECK_FALSE(projection.empty());
    CHECK(projection.size() == 1);
    CHECK(projection.canonical("cluster/server/port").declared == "cluster/server/port");
}

TEST_CASE("a projection says which elements repeat, leaves and containers alike", "[schema][projection]")
{
    schema_projection projection;
    projection.set_key("cluster/server", "name");
    projection.set_repeated("cluster/tag");
    projection.set_repeated_container("cluster/node");

    CHECK(projection.is_repeated("cluster/tag"));
    CHECK(projection.is_repeated("cluster/node"));
    CHECK_FALSE(projection.is_repeated_container("cluster/tag"));
    CHECK(projection.is_repeated_container("cluster/node"));
    CHECK_FALSE(projection.is_repeated("cluster/server"));
    CHECK_FALSE(projection.is_repeated("cluster/server/name"));
    CHECK_FALSE(projection.is_repeated("cluster/tag/label"));
}

TEST_CASE("a repeated leaf counts as declared and fills a projection", "[schema][projection]")
{
    schema_projection projection;
    projection.set_repeated("cluster/server/tag");

    CHECK_FALSE(projection.empty());
    CHECK(projection.size() == 0);

    projection.set_key("cluster/server", "name");
    CHECK_FALSE(projection.canonical("cluster/server/tag").ends_in_key);
}

TEST_CASE("the projection of a schema marks its repeated elements", "[schema][projection]")
{
    std::vector<schema_element> elements = keyed_server();
    elements.push_back(repeated_element("tag", anchor::keyspace("cluster/server")));
    const schema_projection projection = registry_of(elements).projection();

    CHECK(projection.is_repeated("cluster/server/tag"));
    CHECK_FALSE(projection.is_repeated_container("cluster/server/tag"));
    CHECK(projection.is_repeated("cluster/server/route"));
    CHECK(projection.is_repeated_container("cluster/server/route"));
    for(const std::string path : {"cluster", "cluster/server", "cluster/server/name", "cluster/server/port", "cluster/server/route/port", "cluster/server/meta"})
    {
        CAPTURE(path);
        CHECK_FALSE(projection.is_repeated(path));
    }
}

TEST_CASE("the declared paths hold every path that leads to one, once and sorted", "[schema][projection]")
{
    schema_defined_nodes declared;
    declared.insert("cluster/x/y/z");
    declared.insert("cluster/x/y");
    declared.insert("cluster-b/port");
    schema_projection projection(declared);
    projection.set_key("cluster/server", "name");

    CHECK(projection.declared_paths() == std::vector<std::string>{"cluster", "cluster-b", "cluster-b/port", "cluster/server", "cluster/server/name", "cluster/x", "cluster/x/y", "cluster/x/y/z"});
    CHECK(schema_projection().declared_paths().empty());
}

TEST_CASE("the query context lists elements and registered paths and judges a key by them", "[schema][projection]")
{
    const schema_query_context context = space_of(keyed_server()).query_context();

    CHECK(context.declared_paths() == std::vector<std::string>{"cluster", "cluster/server", "cluster/server/meta", "cluster/server/name", "cluster/server/port", "cluster/server/route", "cluster/server/route/port"});
    CHECK_FALSE(context.key_fault("cluster/server", "a"));
    CHECK(context.key_fault("cluster/server", "meta").value_or("").find("collides with a declared element") != std::string::npos);
}

TEST_CASE("the registry, its projection and the query context canonicalize alike", "[schema][projection]")
{
    struct expected_path
    {
        std::string written;
        std::string declared;
    };
    const expected_path at = GENERATE(
            expected_path{"cluster/server/port", "cluster/server/port"},
            expected_path{"cluster/server/a/port", "cluster/server/port"},
            expected_path{"cluster/server/meta", "cluster/server/meta"},
            expected_path{"cluster/server/a/meta", "cluster/server/meta"},
            expected_path{"cluster/server/a/route[2]/port", "cluster/server/route/port"},
            expected_path{"cluster/server/route[0]/port", "cluster/server/route/port"},
            expected_path{"cluster/server[0]/port", "cluster/server/port"},
            expected_path{"cluster/server/a/b/port", "cluster/server/b/port"},
            expected_path{"cluster/server/a/prot", "cluster/server/prot"},
            expected_path{"cluster/server/a", "cluster/server"},
            expected_path{"servr/a/port", "servr/a/port"});
    const schema_registry registry = registry_of(keyed_server());
    CAPTURE(at.written);
    CHECK(registry.canonical(at.written).declared == at.declared);
    CHECK(registry.projection().canonical(at.written).declared == at.declared);
    CHECK(space_of(keyed_server()).query_context().canonicalize(at.written) == at.declared);
}
