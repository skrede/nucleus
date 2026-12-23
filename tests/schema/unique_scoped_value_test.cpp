#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/strain_scope.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <initializer_list>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using values = std::vector<std::pair<std::string, std::string>>;
using layers = std::vector<values>;

constexpr strain_scope_policy file_level = strain_scope_policy::file_level;
constexpr strain_scope_policy space_open = strain_scope_policy::space_open_container_closed;
constexpr strain_scope_policy until_next = strain_scope_policy::container_open_until_next_strain;
constexpr strain_scope_policy policies[] = {file_level, space_open, until_next};
const std::string             unresolved = "reference resolution failed for 'cluster/server/user': absent relative reference target 'cluster/server/host'";

config_space server_space()
{
    const anchor below_server = anchor::keyspace("cluster/server");
    return sealed_space({element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", below_server),
                         element("host", below_server), element("port", below_server), unique_element("user", below_server)});
}

values at(const std::string &instance, const values &content)
{
    values entries;
    for(const auto &[path, text] : content)
        entries.emplace_back("cluster/server/" + (instance.empty() ? std::string{} : instance + "/") + path, text);
    return entries;
}

values both(values first, const values &second)
{
    first.insert(first.end(), second.begin(), second.end());
    return first;
}

load_result stacked(const layers &stack, const std::string &selected, strain_scope_policy scope)
{
    source_stack sources;
    for(const values &layer : stack)
        sources.push_back(source_handle(runtime_source(layer)));
    load_options options;
    options.selection = selected;
    options.scope     = scope;
    return load_config(server_space(), sources, options);
}

void check_refused(const load_result &result, errc code, const std::string &message)
{
    INFO(outcome(result));
    CHECK_FALSE(result);
    CHECK((!result && result.error().code == code));
    CHECK((!result && result.error().message == message));
}

void check_duplicate(const layers &stack, std::initializer_list<std::string> selections, strain_scope_policy scope, const std::string &shared,
                     const std::string &first, const std::string &second)
{
    for(const std::string &selected : selections)
    {
        CAPTURE(scope, selected);
        check_refused(stacked(stack, selected, scope), errc::layering_violation,
                      "unique field 'user' in container 'cluster/server' has duplicate value '" + shared + "' across instances: '" + first + "', '" + second + "'");
    }
}

void check_loads(const layers &stack, const std::string &selected, strain_scope_policy scope, const std::string &loaded)
{
    CAPTURE(scope, selected);
    CHECK(outcome(stacked(stack, selected, scope)) == "loaded " + loaded);
}

}

TEST_CASE("a unique value that the scope keeps out of its instance is not compared", "[schema][unique]")
{
    const layers masked{both(at("a", {{"user", "1"}}), at("b", {{"user", "1"}})), at("b", {{"user", "2"}})};
    for(const strain_scope_policy scope : {file_level, space_open})
        check_duplicate(masked, {"a", "b"}, scope, "1", "a", "b");
    check_loads(masked, "a", until_next, "cluster/server/user=1");
    check_loads(masked, "b", until_next, "cluster/server/user=2");

    const layers created{both(at("a", {{"user", "1"}}), at("b", {{"user", "2"}})), at("b", {{"user", "1"}})};
    for(const strain_scope_policy scope : {file_level, space_open})
    {
        check_loads(created, "a", scope, "cluster/server/user=1");
        check_loads(created, "b", scope, "cluster/server/user=2");
    }
    check_duplicate(created, {"a", "b"}, until_next, "1", "a", "b");
}

TEST_CASE("a unique reference that the scope restores is compared as it resolves", "[schema][unique]")
{
    const layers restored{both(at("b", {{"user", "${rel:host}"}}), at("c", {{"user", "1"}})), both(at("b", {{"user", "2"}}), at("", {{"host", "1"}}))};
    for(const strain_scope_policy scope : {file_level, space_open})
        check_duplicate(restored, {"b", "c"}, scope, "1", "b", "c");
    check_loads(restored, "b", until_next, "cluster/server/host=1 cluster/server/user=2");
    check_loads(restored, "c", until_next, "cluster/server/host=1 cluster/server/user=1");

    const layers beside_unresolved{both(at("b", {{"user", "2"}}), at("c", {{"user", "2"}})),
                                   both(at("a", {{"user", "x${rel:host}"}}), both(at("c", {{"user", "1"}}), at("b", {{"user", "2"}})))};
    for(const strain_scope_policy scope : policies)
        check_duplicate(beside_unresolved, {"a", "b", "c"}, scope, "2", "b", "c");

    const layers unresolved_restored{both(at("a", {{"user", "2"}}), at("c", {{"user", "x${rel:host}"}, {"port", "1"}})),
                                     both(at("a", {{"port", "1"}}), at("c", {{"user", "2"}}))};
    for(const strain_scope_policy scope : policies)
    {
        check_loads(unresolved_restored, "a", scope, scope == until_next ? "cluster/server/port=1 cluster/server/user=2" : "cluster/server/user=2");
        CAPTURE(scope);
        check_refused(stacked(unresolved_restored, "c", scope), errc::unresolved_token, unresolved);
    }
}

TEST_CASE("an instance whose every own write the scope keeps out is not compared", "[schema][unique]")
{
    const values below     = at("a", {{"host", "h"}});
    const values above     = at("", {{"user", "9"}});
    const values literal   = both(at("a", {{"user", "1"}}), at("b", {{"user", "1"}}));
    const values reference = both(at("a", {{"user", "1"}}), at("b", {{"host", "1"}, {"user", "${rel:host}"}}));
    const values inherited = both(at("a", {{"user", "5"}}), both(at("b", {{"user", "1"}}), at("", {{"user", "1"}})));
    for(const strain_scope_policy scope : policies)
    {
        check_loads({below, literal}, "a", scope, "cluster/server/host=h");
        check_loads({below, literal}, "b", scope, "cluster/server/user=1");
        check_loads({below, both(literal, above)}, "a", scope, "cluster/server/host=h cluster/server/user=9");
        check_loads({below, both(literal, above)}, "b", scope, "cluster/server/user=1");
        check_loads({below, reference}, "a", scope, "cluster/server/host=h");
        check_loads({below, reference}, "b", scope, "cluster/server/host=1 cluster/server/user=1");
        check_loads({below, both(reference, above)}, "a", scope, "cluster/server/host=h cluster/server/user=9");
        check_loads({below, both(reference, above)}, "b", scope, "cluster/server/host=1 cluster/server/user=1");
        check_loads({below, inherited}, "a", scope, "cluster/server/host=h cluster/server/user=1");
        check_loads({below, inherited}, "b", scope, "cluster/server/user=1");
    }
}

// A layer that names one instance by its key field gives the others nothing, so it neither hides nor causes a shared value.
TEST_CASE("a layer that gives the key of one instance is not compared in another", "[schema][unique]")
{
    const values named = at("", {{"name", "a"}, {"host", "1"}});
    const auto   base  = [](const std::string &host)
    { return both(at("a", {{"user", "1"}}), at("b", {{"user", "${rel:host}"}, {"host", host}})); };
    const values literals = both(at("a", {{"user", "1"}}), at("b", {{"user", "2"}}));
    for(const strain_scope_policy scope : policies)
    {
        check_duplicate({base("1"), named}, {"a"}, scope, "1", "a", "b");
        check_loads({base("2"), named}, "a", scope, "cluster/server/host=1 cluster/server/name=a cluster/server/user=1");
        check_duplicate({literals, at("", {{"name", "a"}, {"user", "2"}})}, {"a"}, scope, "2", "a", "b");
        check_loads({literals, at("", {{"name", "a"}, {"user", "3"}})}, "a", scope, "cluster/server/name=a cluster/server/user=3");
    }
}
