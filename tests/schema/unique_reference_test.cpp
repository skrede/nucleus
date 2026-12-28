#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/strain_scope.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/tokenizer/tree_tokenizer.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using values = std::vector<std::pair<std::string, std::string>>;

const anchor       below_server = anchor::keyspace("cluster/server");
const load_options select_a{.selection = "a"};

// cluster / {region, server / {host, alias, user (unique), profile / login (unique), node[] / port}}
std::vector<schema_element> server_elements(bool keyed)
{
    std::vector<schema_element> elements{element("cluster", anchor::root()),
                                         element("region", anchor::keyspace("cluster")),
                                         keyed ? element("server", anchor::keyspace("cluster")) : repeated_element("server", anchor::keyspace("cluster"))};
    if(keyed)
        elements.push_back(primary_key_element("name", below_server));
    for(const schema_element &each : {element("host", below_server), element("alias", below_server), unique_element("user", below_server), element("profile", below_server),
                                      unique_element("login", anchor::keyspace("cluster/server/profile")), repeated_element("node", below_server),
                                      element("port", anchor::keyspace("cluster/server/node"))})
        elements.push_back(each);
    return elements;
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

std::string by_key(const values &first, const values &second, const load_options &options = select_a)
{
    return outcome_with_reason(load_values(sealed_space(server_elements(true)), both(at("/a", first), at("/b", second)), options));
}

load_result over(const values &below, const values &above, strain_scope_policy scope)
{
    load_options options = select_a;
    options.scope        = scope;
    return load_config(sealed_space(server_elements(true)), source_stack{runtime_source(below), runtime_source(above)}, options);
}

// By key with either instance selected, by ordinal, and as a repeated container.
void check_same_verdict(const values &first, const values &second, bool loads)
{
    const values indexed = both(at("[0]", first), at("[1]", second));
    CAPTURE(indexed);
    for(const std::string selected : {"a", "b"})
        CHECK(by_key(first, second, {.selection = selected}).starts_with("loaded") == loads);
    for(const bool keyed : {true, false})
        CHECK(outcome(load_values(sealed_space(server_elements(keyed)), indexed)).starts_with("loaded") == loads);
}

void check_shared(const load_result &result, const std::string &field, const std::string &text)
{
    INFO(outcome(result));
    REQUIRE_FALSE(result);
    CHECK(result.error().code == errc::layering_violation);
    CHECK(result.error().message == "unique field '" + field + "' in container 'cluster/server' has duplicate value '" + text + "' across instances: 'a', 'b'");
}

}

TEST_CASE("a unique field is compared by the value that its reference resolves to", "[schema][unique]")
{
    check_same_verdict({{"host", "1"}, {"user", "${rel:host}"}}, {{"host", "2"}, {"user", "${rel:host}"}}, true);
    check_same_verdict({{"host", "1"}, {"user", "${rel:host}"}}, {{"host", "1"}, {"user", "${rel:host}"}}, false);
    check_same_verdict({{"host", "1"}, {"user", "${rel:host}"}}, {{"user", "1"}}, false);
    check_same_verdict({{"host", "1"}, {"user", "${rel:host}"}}, {{"user", "2"}}, true);
    check_same_verdict({{"host", "1"}, {"user", "${rel:alias}"}, {"alias", "${rel:host}"}}, {{"user", "${rel:host ?? 1}"}}, false);
    check_same_verdict({{"host", "1"}, {"user", "x-${rel:host}"}}, {{"host", "2"}, {"user", "x-${rel:host}"}}, true);
    check_same_verdict({{"host", "1"}, {"profile/login", "${rel:../host}"}}, {{"host", "2"}, {"profile/login", "${rel:../host}"}}, true);
    check_same_verdict({{"host", "1"}, {"profile/login", "${rel:../host}"}}, {{"profile/login", "1"}}, false);
}

TEST_CASE("a refused unique value is named as it resolves", "[schema][unique]")
{
    const config_space space = sealed_space(server_elements(true));
    check_shared(load_values(space, both(at("/a", {{"host", "1"}, {"user", "${rel:host}"}}), at("/b", {{"user", "1"}})), select_a), "user", "1");
    check_shared(load_values(space, both(at("/a", {{"host", "1"}, {"profile/login", "${rel:../host}"}}), at("/b", {{"profile/login", "1"}})), select_a), "profile/login", "1");
    check_shared(load_values(space, both(at("/a", {{"name", "a"}, {"host", "1"}, {"user", "${server.host}"}}), at("/b", {{"name", "b"}, {"host", "1"}, {"user", "${server.host}"}})), select_a),
                 "user", "1");
}

TEST_CASE("a reference of an instance reads what that instance would load", "[schema][unique]")
{
    CHECK(by_key({{"name", "a"}, {"user", "${server.name}"}}, {{"name", "b"}, {"user", "${server.name}"}}) == "loaded cluster/server/name=a cluster/server/user=a");
    CHECK(by_key({{"host", "1"}, {"user", "${abs:cluster/server/host}"}}, {{"host", "2"}, {"user", "${abs:cluster/server/host}"}}) == "loaded cluster/server/host=1 cluster/server/user=1");

    const config_space space = sealed_space(server_elements(true));
    const values       users = both(at("/a", {{"user", "${rel:host}"}}), at("/b", {{"user", "${rel:host}"}}));
    check_shared(load_values(space, both(at("", {{"host", "9"}}), users), select_a), "user", "9");
    CHECK(outcome(load_values(space, both(both(at("", {{"host", "9"}}), at("/b", {{"host", "2"}})), users), select_a)) == "loaded cluster/server/host=9 cluster/server/user=9");
    CHECK(outcome(load_values(space, both(both(at("", {{"user", "${rel:host}"}}), at("/a", {{"host", "1"}})), at("/b", {{"user", "1"}})), select_a)) == "loaded cluster/server/host=1 cluster/server/user=1");
}

TEST_CASE("a reference of an instance reads only what the scope admits for it", "[schema][unique]")
{
    const values below = both(at("/a", {{"host", "1"}, {"user", "${rel:host}"}}), at("/b", {{"host", "2"}, {"user", "${rel:host}"}}));
    CHECK(outcome(over(below, at("/b", {{"host", "1"}}), strain_scope_policy::space_open_container_closed)) == "loaded cluster/server/host=1 cluster/server/user=1");
    check_shared(over(below, at("/b", {{"host", "1"}}), strain_scope_policy::container_open_until_next_strain), "user", "1");
    check_shared(over(below, at("", {{"host", "7"}}), strain_scope_policy::space_open_container_closed), "user", "7");
    CHECK(outcome(over(below, at("/b", {{"host", "1"}}), strain_scope_policy::file_level)) == "loaded cluster/server/host=1 cluster/server/user=1");
    const values alike = both(at("/a", {{"host", "2"}, {"user", "${rel:host}"}}), at("/b", {{"host", "2"}, {"user", "${rel:host}"}}));
    check_shared(over(alike, at("/b", {{"host", "1"}}), strain_scope_policy::file_level), "user", "2");
}

TEST_CASE("a reference that does not resolve is reported only for the selected instance", "[schema][unique]")
{
    const std::string loaded = "loaded cluster/server/user=1";
    CHECK(by_key({{"user", "1"}}, {{"user", "${rel:host}"}}) == loaded);
    CHECK(by_key({{"user", "1"}}, {{"user", "${rel:user}"}}) == loaded);
    CHECK(by_key({{"user", "1"}}, {{"user", "${rel:host}"}, {"host", "${rel:alias}"}, {"alias", "${rel:host}"}}) == loaded);
    CHECK(by_key({{"user", "1"}}, {{"user", "${rel:../../../x}"}}) == loaded);
    CHECK(by_key({{"user", "1"}}, {{"user", "${rel:host}"}}, {.selection = "b"}) ==
          "unresolved_token: reference resolution failed for 'cluster/server/user': absent relative reference target 'cluster/server/host'");
}

TEST_CASE("references of an instance that is not selected cost the load nothing", "[schema][unique]")
{
    std::vector<schema_element> elements = server_elements(true);
    values                      entries  = both(at("/a", {{"host", "1"}, {"user", "${rel:host}"}}), at("/b", {{"user", "${rel:step60}"}, {"step0", "text"}}));
    elements.push_back(element("step0", below_server));
    for(std::int32_t step = 1; step <= 60; ++step)
    {
        const std::string before = "${rel:step" + std::to_string(step - 1) + "}";
        elements.push_back(element("step" + std::to_string(step), below_server));
        entries.emplace_back("cluster/server/b/step" + std::to_string(step), before + before);
    }
    CHECK(outcome(load_values(sealed_space(elements), entries, {.selection = "a", .expansion_budget = 1})) == "loaded cluster/server/host=1 cluster/server/user=1");
}

TEST_CASE("a tree tokenizer of the host is called only for the selected instance", "[schema][unique]")
{
    std::int32_t         calls = 0;
    config_space_builder builder;
    for(const schema_element &each : server_elements(true))
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.install_tree_tokenizer(tree_tokenizer("vault", [&calls](const tree_access &access) -> token_result
                                                          { ++calls; return "secret-" + std::string(access.field_name); })));
    const config_space space = builder_result_test::built(builder);
    const auto         users = [&space](const values &first, const values &second)
    { return load_values(space, both(at("/a", first), at("/b", second)), select_a); };

    check_shared(users({{"user", "${vault.x}"}}, {{"user", "${vault.x}"}}), "user", "${vault.x}");
    check_shared(users({{"host", "1"}, {"user", "${vault.x}-${rel:host}"}}, {{"host", "1"}, {"user", "${vault.x}-${rel:host}"}}), "user", "${vault.x}-1");
    CHECK(calls == 0);
    CHECK(outcome(users({{"host", "1"}, {"user", "${vault.x}-${rel:host}"}}, {{"host", "2"}, {"user", "${vault.x}-${rel:host}"}})) == "loaded cluster/server/host=1 cluster/server/user=secret-x-1");
    CHECK(outcome(users({{"host", "${vault.x}"}, {"user", "${rel:host}"}}, {{"user", "${vault.x}"}})) == "loaded cluster/server/host=secret-x cluster/server/user=secret-x");
    CHECK(calls == 2);

    for(const std::string name : {"x", "it's'", R"(a'"'b"'")"})
    {
        const std::string token = "${vault." + name + "}";
        const std::string other = "${vault." + name + "z}";
        CHECK(outcome(users({{"user", token}}, {{"user", "1"}})) == "loaded cluster/server/user=secret-" + name);
        CHECK(outcome(users({{"user", token}}, {{"user", other}})) == "loaded cluster/server/user=secret-" + name);
        check_shared(users({{"user", token}}, {{"user", token}}), "user", token);
    }
    CHECK(calls == 8);
}
