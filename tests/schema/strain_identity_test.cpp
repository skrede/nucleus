#include "known_failing/load_test_support.h"

#include "nucleus/strain_scope.h"
#include "nucleus/config_space.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/argv_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/keyspace/provenance.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <sstream>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using values = std::vector<std::pair<std::string, std::string>>;
using layers = std::vector<values>;

constexpr strain_scope_policy space_open = strain_scope_policy::space_open_container_closed;
constexpr strain_scope_policy until_next = strain_scope_policy::container_open_until_next_strain;
constexpr strain_scope_policy policies[] = {strain_scope_policy::file_level, space_open, until_next};

const std::string read_only = "layering_violation: identity field 'cluster/server/name' is read-only";

const values own_name{{"a/name", "a"}, {"a/port", "1"}};
const values no_name{{"a/port", "1"}};

// cluster / server (keyed by name) / {host, port, user (unique), route[] / {port, method}}
config_space server_space()
{
    const anchor server = anchor::keyspace("cluster/server");
    const anchor route  = anchor::keyspace("cluster/server/route");
    return sealed_space({element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server), element("host", server),
                         element("port", server), unique_element("user", server), repeated_element("route", server), element("port", route), element("method", route)});
}

source_handle runtime_layer(values content)
{
    for(auto &[path, text] : content)
        path.insert(0, "cluster/server/");
    return source_handle(runtime_source(std::move(content)));
}

source_stack stack_of(const layers &content)
{
    source_stack stack;
    for(const values &layer : content)
        stack.push_back(runtime_layer(layer));
    return stack;
}

std::string loaded(const layers &content, strain_scope_policy scope = space_open)
{
    return outcome_with_reason(load_config(server_space(), stack_of(content), {.selection = "a", .scope = scope}));
}

// The flat key field above the instance, in its layer and below it.
std::vector<layers> around(const values &instance, const std::string &named)
{
    values both = instance;
    both.emplace_back("name", named);
    return {{instance, {{"name", named}}}, {both}, {{{"name", named}}, instance}};
}

std::string chained(load_options options)
{
    options.document_paths = {"base", "top"};
    options.make_document  = [](const std::string &path)
    { return runtime_layer(path == "base" ? own_name : values{{"name", "b"}, {"port", "2"}}); };
    return outcome_with_reason(load_config(server_space(), source_stack{}, options));
}

std::vector<std::string> rendered_flags(const layers &base, const load_options &options)
{
    const load_result result = load_config(server_space(), stack_of(base), options);
    REQUIRE(result);
    const auto rendered = argv::render_document(*result);
    REQUIRE(rendered);
    std::vector<std::string> flags;
    std::istringstream       lines(*rendered);
    for(std::string line; std::getline(lines, line);)
        flags.push_back(line);
    return flags;
}

std::string replayed(const layers &base, const std::vector<std::string> &flags, const load_options &options)
{
    source_stack stack = stack_of(base);
    stack.push_back(source_handle(argv_source(flags)));
    return outcome_with_reason(load_config(server_space(), stack, options));
}

}

// The key field of a named instance is its identity, so content that names no instance may only restate it (docs/api-using.md, "Keying
// model: primary key, uniqueness, strains").
TEST_CASE("a flat key field that restates the key of the selected instance loads in every layer", "[schema][strain][identity]")
{
    for(const strain_scope_policy scope : policies)
        for(const values &instance : {own_name, no_name})
            for(const layers &content : around(instance, "a"))
                CHECK(loaded(content, scope) == "loaded cluster/server/name=a cluster/server/port=1");
}

TEST_CASE("the last key field that a layer gives is the one compared", "[schema][strain][identity]")
{
    CHECK(loaded({no_name, {{"name", "b"}, {"name", "a"}}}) == "loaded cluster/server/name=a cluster/server/port=1");
    CHECK(loaded({no_name, {{"name", "a"}, {"name", "b"}}}).starts_with(read_only));
}

TEST_CASE("the instance keeps its own origin for a restated key", "[schema][strain][identity]")
{
    const std::vector<layers>      content = around(own_name, "a");
    const std::vector<std::size_t> own_rank{0, 0, 1};
    for(std::size_t i = 0; i != content.size(); ++i)
    {
        const load_result result = load_config(server_space(), stack_of(content[i]), {.selection = "a"});
        REQUIRE(result);
        CHECK(result->provenance_of("cluster/server/name")->rank == own_rank[i]);
    }
}

TEST_CASE("a flat key field that names another instance is refused in every layer", "[schema][strain][identity]")
{
    for(const strain_scope_policy scope : policies)
        for(const values &instance : {own_name, no_name})
            for(const layers &content : around(instance, "b"))
            {
                CAPTURE(static_cast<int>(scope), instance.size(), content.size(), content.front().front().first);
                CHECK(loaded(content, scope).starts_with(read_only));
            }
}

TEST_CASE("a flag that names another instance is refused over a document and over flat content", "[schema][strain][identity]")
{
    const auto over = [](source_handle base, const std::string &name)
    {
        source_stack stack;
        stack.push_back(std::move(base));
        stack.push_back(source_handle(argv_source(std::vector<std::string>{"--cluster-server-name=" + name})));
        return outcome_with_reason(load_config(server_space(), stack, {.selection = "a"}));
    };
    const auto document = []
    { return source_handle(xml_source::from(xml_source_options::of_string(R"(<cluster><server name="a"><port>1</port></server></cluster>)"))); };
    CHECK(over(runtime_layer(no_name), "b").starts_with(read_only));
    CHECK(over(document(), "b").starts_with(read_only));
    CHECK(over(document(), "a") == "loaded cluster/server/name=a cluster/server/port=1");
}

// Under file_level a later document gives nothing without naming the instance (docs/api-using.md, the policy table).
TEST_CASE("a key field that the scope policy keeps out is not compared", "[schema][strain][identity]")
{
    CHECK(chained({.selection = "a", .scope = strain_scope_policy::file_level}) == "loaded cluster/server/name=a cluster/server/port=1");
    CHECK(chained({.selection = "a", .scope = space_open}).starts_with(read_only));
    CHECK(chained({.selection = "a", .scope = until_next}).starts_with(read_only));
}

TEST_CASE("a flat key field that holds a reference is compared once it resolves", "[schema][strain][identity]")
{
    const std::string reference = "${rel:host}";
    const std::string differs   = "schema_violation: schema validation failed:\n  - primary-key value 'b' at 'cluster/server/name' disagrees with the instance 'a' it is written in";
    const values      host_b{{"a/host", "b"}};
    CHECK(loaded({host_b, {{"name", reference}}}) == differs);
    CHECK(loaded({{{"name", reference}}, host_b}) == differs);
    CHECK(loaded({{{"a/host", "a"}}, {{"name", reference}}}) == "loaded cluster/server/host=a cluster/server/name=a");
    const values named_b{{"a/name", "a"}, {"a/host", "b"}};
    CHECK(loaded({named_b, {{"name", reference}}}).starts_with(read_only));
    CHECK(loaded({{{"name", reference}}, named_b}) == "loaded cluster/server/host=b cluster/server/name=a");
}

// docs/cli-grammar.md, "Flat replay and repeated anchors".
TEST_CASE("the flags of a strain replay over its base and are refused for another strain", "[schema][strain][identity]")
{
    const layers      one{{{"a/name", "a"}, {"a/port", "1"}, {"a/user", "u"}, {"a/route[0]/port", "80"}, {"a/route[0]/method", "get"}, {"a/route[1]/port", "443"}}};
    const layers      two{one.front(), {{"b/name", "b"}, {"b/port", "2"}, {"b/user", "v"}, {"b/route[0]/port", "81"}}};
    const std::string expected = "loaded cluster/server/name=a cluster/server/port=1 cluster/server/route[0]/method=get cluster/server/route[0]/port=80 "
                                 "cluster/server/route[1]/port=443 cluster/server/user=u";
    CHECK(replayed(one, rendered_flags(one, {}), {}) == expected);
    CHECK(replayed(two, rendered_flags(two, {.selection = "a"}), {.selection = "a"}) == expected);
    CHECK(replayed(two, rendered_flags(two, {.selection = "a"}), {.selection = "b"}).starts_with(read_only));
}
