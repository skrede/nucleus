#include "known_failing/load_test_support.h"

#include "nucleus/config_space.h"
#include "nucleus/strain_scope.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using policy = strain_scope_policy;
using layer  = std::vector<std::pair<std::string, std::string>>;

const std::string nested = "cluster/server/";

config_space space_keyed_at_the_root()
{
    return sealed_space({primary_key_element("name", anchor::root()),
                         element("port", anchor::root()),
                         element("auth", anchor::root()),
                         element("user", anchor::keyspace("auth"))});
}

config_space space_keyed_below_the_root()
{
    return sealed_space({element("cluster", anchor::root()),
                         element("server", anchor::keyspace("cluster")),
                         primary_key_element("name", anchor::keyspace("cluster/server")),
                         element("port", anchor::keyspace("cluster/server")),
                         element("auth", anchor::keyspace("cluster/server")),
                         element("user", anchor::keyspace("cluster/server/auth"))});
}

std::string outcome_of(const config_space &space, const std::string &prefix, const std::vector<layer> &layers, policy scope)
{
    source_stack stack;
    for(layer values : layers)
    {
        for(auto &[path, text] : values)
            path.insert(0, prefix);
        stack.push_back(source_handle(runtime_source(std::move(values))));
    }
    std::string text = outcome(load_config(space, stack, {.selection = "a", .scope = scope}));
    for(std::size_t at = text.find(prefix); !prefix.empty() && at != std::string::npos; at = text.find(prefix))
        text.erase(at, prefix.size());
    return text;
}

// `open` is the expectation under container_open_until_next_strain, `closed` the one under the other two.
void check_layers(const std::vector<layer> &layers, const std::string &closed, const std::string &open)
{
    for(const policy scope : {policy::file_level, policy::space_open_container_closed, policy::container_open_until_next_strain})
    {
        CAPTURE(scope);
        const std::string expected = "loaded " + (scope == policy::container_open_until_next_strain ? open : closed);
        CHECK(outcome_of(space_keyed_at_the_root(), "", layers, scope) == expected);
        CHECK(outcome_of(space_keyed_below_the_root(), nested, layers, scope) == expected);
    }
}

}

TEST_CASE("a field a second layer sets again keeps its value beneath a key at the root", "[schema][root_key][layers]")
{
    check_layers({{{"a/port", "1"}, {"a/auth/user", "u"}}, {{"a/port", "2"}}},
                 "auth/user=u port=1", "auth/user=u port=2");
}

TEST_CASE("a general value does not take the place of a field beneath a key at the root", "[schema][root_key][layers]")
{
    check_layers({{{"a/auth/user", "2"}, {"auth/user", "3"}, {"a/port", "9"}}, {{"a/auth/user", "5"}}},
                 "auth/user=2 port=9", "auth/user=5 port=9");
}

TEST_CASE("a second layer restating the only field leaves the instance beneath a key at the root", "[schema][root_key][layers]")
{
    check_layers({{{"a/port", "1"}}, {{"a/port", "1"}}}, "port=1", "port=1");
}

TEST_CASE("a competing instance between two layers leaves the selected one beneath a key at the root", "[schema][root_key][layers]")
{
    check_layers({{{"a/port", "1"}}, {{"b/port", "5"}}, {{"a/port", "2"}}}, "port=1", "port=1");
}
