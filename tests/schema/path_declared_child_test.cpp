#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/constraint_group.h"

#include "nucleus/query/node_role.h"
#include "nucleus/query/schema_query_context.h"

#include "nucleus/config_source/source_stack.h"

#include "nucleus/xml/xml_source.h"
#include "nucleus/xml/xml_emitter.h"

#include "nucleus/env/env_emitter.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/argv_emitter.h"

#include "nucleus/runtime/runtime_source.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

config_space_builder nodes_with_a_declared_path()
{
    config_space_builder builder;
    REQUIRE(builder.register_element(element("c", anchor::root())));
    REQUIRE(builder.register_element(repeated_element("n", anchor::keyspace("c"))));
    REQUIRE(builder.register_schema("c/n/p"));
    REQUIRE(builder.register_element(unique_element("u", anchor::keyspace("c/n/p"))));
    REQUIRE(builder.register_element(element("a", anchor::keyspace("c/n/p"))));
    REQUIRE(builder.register_element(element("b", anchor::keyspace("c/n/p"))));
    return builder;
}

config_space nodes()
{
    config_space_builder builder = nodes_with_a_declared_path();
    return builder_result_test::built(builder);
}

config_space keyed_nodes()
{
    config_space_builder builder;
    REQUIRE(builder.register_element(element("c", anchor::root())));
    REQUIRE(builder.register_element(element("s", anchor::keyspace("c"))));
    REQUIRE(builder.register_element(primary_key_element("name", anchor::keyspace("c/s"))));
    REQUIRE(builder.register_element(repeated_element("n", anchor::keyspace("c/s"))));
    REQUIRE(builder.register_schema("c/s/n/port"));
    return builder_result_test::built(builder);
}

config_space token_declared_by_path()
{
    config_space_builder builder;
    REQUIRE(builder.register_element(element("c", anchor::root())));
    REQUIRE(builder.register_element(element("auth", anchor::keyspace("c"))));
    REQUIRE(builder.register_schema("c/auth/token"));
    return builder_result_test::built(builder);
}

load_result load_document(const config_space &space, const std::string &text, const load_options &options = {})
{
    return load_config(space, source_stack{xml_source::from(xml_source_options::of_string(text))}, options);
}

void check_refused(const load_result &result, errc code, const std::string &named)
{
    INFO(outcome(result));
    REQUIRE_FALSE(result);
    CHECK(result.error().code == code);
    CAPTURE(result.error().message);
    CHECK(result.error().message.find(named) != std::string::npos);
}

}

TEST_CASE("a document keeps every instance whose only child is declared by path", "[schema][path_declared]")
{
    CHECK(outcome(load_document(nodes(), "<c><n><p><u>1</u></p></n><n><p><u>2</u></p></n></c>")) == "loaded c/n[0]/p/u=1 c/n[1]/p/u=2");
    CHECK(outcome(load_document(nodes(), "<c><n><p><u>1</u></p></n></c>")) == "loaded c/n[0]/p/u=1");
}

TEST_CASE("a unique field beneath a path-declared child is compared across instances", "[schema][path_declared]")
{
    check_refused(load_document(nodes(), "<c><n><p><u>1</u></p></n><n><p><u>1</u></p></n></c>"),
                  errc::schema_violation, "unique field 'c/n/p/u'");
}

TEST_CASE("a group on a path-declared child is judged per instance", "[schema][path_declared]")
{
    config_space_builder builder = nodes_with_a_declared_path();
    REQUIRE(builder.register_constraint_group(exclusion_group("form", anchor::keyspace("c/n/p")).members({"a", "b"}).exactly(1)));
    CHECK(outcome(load_document(builder_result_test::built(builder), "<c><n><p a='1'/></n><n><p b='2'/></n></c>")) == "loaded c/n[0]/p/a=1 c/n[1]/p/b=2");
}

TEST_CASE("extend on an instance whose only child is declared by path is refused", "[schema][path_declared]")
{
    check_refused(load_document(nodes(), "<c><n extend='wide'><p><u>1</u></p></n></c>"), errc::layering_violation, "'c/n'");
}

TEST_CASE("a flat path through a container with a path-declared child names an instance", "[schema][path_declared]")
{
    check_refused(load_values(nodes(), {{"c/n/p/u", "1"}}), errc::malformed_source, "addresses repeated container 'c/n' without naming an instance");
    check_refused(load_values(keyed_nodes(), {{"c/s/a/n/port", "1"}}, {.selection = "a"}), errc::malformed_source, "without naming an instance");
    CHECK(outcome(load_values(keyed_nodes(), {{"c/s/a/n[0]/port", "1"}}, {.selection = "a"})) == "loaded c/s/n[0]/port=1");
}

TEST_CASE("a higher layer replaces an instance with a path-declared child whole", "[schema][path_declared]")
{
    const load_result result = load_config(nodes(), source_stack{runtime_source({{"c/n[0]/p/a", "1"}, {"c/n[0]/p/b", "h"}}), runtime_source({{"c/n[0]/p/a", "2"}})}, {});
    CHECK(outcome(result) == "loaded c/n[0]/p/a=2");
}

TEST_CASE("a flag addresses an instance with a path-declared child by its ordinal", "[schema][path_declared]")
{
    const config_space space = nodes();
    for(const bool strict : {false, true})
    {
        CAPTURE(strict);
        argv_source flags(std::vector<std::string>{"--c-n-0-p-a=9"});
        if(strict)
            flags.recognize_with(recognizer_of(space));
        CHECK(outcome(load_config(space, source_stack{runtime_source({{"c/n[0]/p/a", "1"}}), std::move(flags)}, {})) == "loaded c/n[0]/p/a=9");
    }
}

TEST_CASE("a keyed instance keeps every nested instance whose child is declared by path", "[schema][path_declared]")
{
    const std::string routes = "<n><port>1</port></n><n><port>2</port></n></s></c>";
    CHECK(outcome(load_document(keyed_nodes(), "<c><s>" + routes)) == "loaded c/s/n[0]/port=1 c/s/n[1]/port=2");
    CHECK(outcome(load_document(keyed_nodes(), "<c><s name='a'>" + routes, {.selection = "a"})) == "loaded c/s/n[0]/port=1 c/s/n[1]/port=2 c/s/name=a");
}

TEST_CASE("the query context counts a child declared by path", "[schema][path_declared]")
{
    const schema_query_context roles = nodes().query_context();
    CHECK(roles.role_of("c") == node_role::container);
    CHECK(roles.role_of("c/n/p") == node_role::container);
    CHECK(roles.role_of("c/n") == node_role::repeated_container);
    CHECK(roles.is_repeated_container("c/n"));
    CHECK(roles.role_of("c/n/p/u") == node_role::leaf);
    CHECK(roles.role_of("c/other") == node_role::leaf);
    CHECK(keyed_nodes().query_context().role_of("c/s/name") == node_role::primary_key);
}

TEST_CASE("a flat template leaves out a container whose child is declared by path", "[schema][path_declared]")
{
    const auto variables = env::render_template(token_declared_by_path());
    const auto flags     = argv::render_template(token_declared_by_path());
    REQUIRE(variables);
    REQUIRE(flags);
    CHECK(variables.value() == "");
    CHECK(flags.value() == "");
}

TEST_CASE("a document is not rendered with a value on a container whose child is declared by path", "[schema][path_declared]")
{
    const config_space leaf   = sealed_space({element("c", anchor::root()), element("auth", anchor::keyspace("c"))});
    const load_result  loaded = load_values(leaf, {{"c/auth", "1"}});
    REQUIRE(loaded);
    const auto rendered = xml::render_document(loaded.value(), token_declared_by_path());
    REQUIRE_FALSE(rendered);
    CHECK(rendered.error().code == errc::malformed_source);
    CHECK(rendered.error().message.find("schema path 'c/auth' is structural") != std::string::npos);
}
