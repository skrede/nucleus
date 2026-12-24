#include "schema/leaf_list_test_support.h"

#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/schema.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/keyspace/provenance.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace nucleus;
using namespace nucleus::leaf_list_test;

namespace {

template<typename... Layers>
std::string stacked(const Layers &...layers)
{
    return loaded(list_space(), {}, runtime_layer(layers)...);
}

template<typename... Layers>
std::string scoped(strain_scope_policy scope, const Layers &...layers)
{
    return loaded(list_space(), {.selection = "a", .scope = scope}, runtime_layer(layers)...);
}

std::string layer_of(const config &result, const std::string &path)
{
    const origin *recorded = result.provenance_of(path);
    return recorded != nullptr ? recorded->layer : "none";
}

const values lower_two{{"tag", "a"}, {"tag", "b"}};
const values node_two{{"node[0]/label", "L"}, {"node[0]/tag", "a"}, {"node[0]/tag", "b"}};
const values own_two{{"server/a/tag", "p"}, {"server/a/tag", "q"}};

}

// docs/keyed-composition.md, "Merge modes": ordinals from 0 without a gap and plain entries give the whole list, other ordinals single elements, and the result has no gap.
TEST_CASE("ordinals from zero without a gap replace the lower list, and others replace or add single elements", "[schema][leaf_list]")
{
    CHECK(stacked(values{{"tag", "a"}}, values{{"tag[2]", "z"}}) == "loaded tag[0]=a tag[1]=z");
    CHECK(stacked(lower_two, values{{"tag[0]", "z"}}) == "loaded tag[0]=z");
    CHECK(stacked(lower_two, values{{"tag[1]", "y"}, {"tag[0]", "x"}}) == "loaded tag[0]=x tag[1]=y");
    CHECK(stacked(values{{"tag[0]", "a"}, {"tag[1]", "b"}}, values{{"tag[0]", "z"}}) == "loaded tag[0]=z");
    CHECK(loaded(list_space(), {}, runtime_layer(lower_two), argv_layer({"--cluster-tag[2]=z"})) == "loaded tag[0]=a tag[1]=b tag[2]=z");
}

TEST_CASE("a plain entry replaces the lower list whole", "[schema][leaf_list]")
{
    CHECK(stacked(lower_two, values{{"tag", "z"}}) == "loaded tag[0]=z");
    CHECK(stacked(values{{"tag[3]", "a"}, {"tag[7]", "b"}}, values{{"tag", "z"}}) == "loaded tag[0]=z");
}

TEST_CASE("a list closes up in the order of its ordinals", "[schema][leaf_list]")
{
    CHECK(stacked(values{{"tag[10]", "y"}, {"tag[9]", "x"}, {"node[0]/tag[2]", "z"}}) == "loaded node[0]/tag[0]=z tag[0]=x tag[1]=y");
    CHECK(stacked(values{{"tag[2]", "x"}, {"tag[3]", "y"}, {"tag[10]", "z"}}) == "loaded tag[0]=x tag[1]=y tag[2]=z");
    CHECK(loaded(list_space(), {}, source_handle(runtime_source({{"top[4]", "u"}, {"top[2]", "t"}}))) == "loaded top[0]=t top[1]=u");
}

TEST_CASE("an ordinal names an element as the layers wrote it, and the list closes up after the last", "[schema][leaf_list]")
{
    CHECK(stacked(lower_two, values{{"tag[5]", "c"}}, values{{"tag[5]", "d"}}) == "loaded tag[0]=a tag[1]=b tag[2]=d");
    CHECK(stacked(lower_two, values{{"tag[5]", "c"}}, values{{"tag[2]", "d"}}) == "loaded tag[0]=a tag[1]=b tag[2]=d tag[3]=c");
}

TEST_CASE("the list of a replaced instance closes up, and the instance keeps its ordinal", "[schema][leaf_list]")
{
    CHECK(stacked(node_two, values{{"node[0]/label", "N"}, {"node[0]/tag[2]", "z"}}) == "loaded node[0]/label=N node[0]/tag[0]=z");
    CHECK(stacked(values{{"node[2]/port", "1"}}) == "loaded node[2]/port=1");
    CHECK(stacked(values{{"node[2]/port", "1"}, {"node[2]/tag[4]", "z"}}) == "loaded node[2]/port=1 node[2]/tag[0]=z");
}

TEST_CASE("a list of the selected instance closes up in every part that the scope admits", "[schema][leaf_list][strain]")
{
    for(const strain_scope_policy scope : policies)
    {
        const std::string own = scope == until_next ? "loaded tag[0]=z" : "loaded tag[0]=p tag[1]=q";
        CHECK(scoped(scope, own_two, values{{"server/tag[0]", "z"}}) == "loaded tag[0]=z");
        CHECK(scoped(scope, own_two, values{{"server/a/tag[0]", "z"}}) == own);
        CHECK(scoped(scope, own_two, values{{"server/tag[7]", "z"}}) == "loaded tag[0]=p tag[1]=q tag[2]=z");
        CHECK(scoped(scope, values{{"server/a/node[2]/tag[4]", "x"}, {"node[2]/tag[4]", "y"}}) == "loaded node[2]/tag[0]=y node[0]/tag[0]=x");
    }
}

// The lower list stays beside what the layer gives, so its elements must not hide that the layer gives the list twice.
TEST_CASE("a list given through the instance and without naming it is refused over a lower list as well", "[schema][leaf_list][strain]")
{
    const std::string twice = "layering_violation: source 'stack[1]' gives 'cluster/server/tag' twice: through the instance 'a' and without naming it";
    CHECK(scoped(until_next, own_two, values{{"server/a/tag[1]", "x"}, {"server/tag[2]", "y"}}) == twice);
    CHECK(scoped(until_next, own_two, values{{"server/tag[1]", "x"}, {"server/a/tag[2]", "y"}}) == twice);
}

TEST_CASE("a list inside an element merged by key closes up", "[schema][leaf_list][keyed]")
{
    for(const merge_mode mode : {merge_mode::unite, merge_mode::replace_by_key})
        for(const std::string server : {"server/a", "server[0]", "server"})
        {
            const std::string route  = server + "/route[0]/";
            const std::string result = server == "server[0]" ? route : "route[0]/";
            const values      given{{route + "id", "x"}, {route + "hop[2]", "z"}, {route + "leg[1]/stop[3]", "s"}};
            CHECK(loaded(list_space(mode), {}, runtime_layer(given)) == "loaded " + result + "hop[0]=z " + result + "id=x " + result + "leg[1]/stop[0]=s");
        }
}

TEST_CASE("the lists of instances named by ordinal close up, inherited ones included", "[schema][leaf_list][ordinal]")
{
    CHECK(stacked(values{{"server[0]/tag[3]", "x"}, {"server[1]/node[1]/tag[3]", "y"}}) == "loaded server[0]/tag[0]=x server[1]/node[1]/tag[0]=y");
    CHECK(stacked(values{{"server/tag[2]", "s"}, {"server/tag[5]", "t"}, {"server/node[1]/tag[4]", "u"}, {"server[0]/user", "h"}, {"server[1]/tag[2]", "o"}}) ==
          "loaded server[0]/node[1]/tag[0]=u server[0]/tag[0]=s server[0]/tag[1]=t server[0]/user=h server[1]/node[1]/tag[0]=u server[1]/tag[0]=o server[1]/tag[1]=t");
    CHECK(stacked(values{{"server/tag", "s"}, {"server/tag", "t"}, {"server[0]/tag[1]", "o"}, {"tag[3]", "c"}}) == "loaded server[0]/tag[0]=s server[0]/tag[1]=o tag[0]=c");
}

TEST_CASE("a moved element keeps the layer that gave it", "[schema][leaf_list][provenance]")
{
    source_stack      stack{runtime_layer(lower_two), runtime_layer({{"tag[7]", "z"}, {"server/a/tag[3]", "x"}})};
    const load_result result = load_config(list_space(), stack);
    REQUIRE(result);
    CHECK(layer_of(*result, "cluster/tag[1]") == "stack[0]");
    CHECK(layer_of(*result, "cluster/tag[2]") == "stack[1]");
    CHECK(layer_of(*result, "cluster/server/tag[0]") == "stack[1]");
    CHECK(layer_of(*result, "cluster/tag[7]") == "none");
}

TEST_CASE("an override names an element as the layers wrote it, and what it adds closes up as well", "[schema][leaf_list][argv]")
{
    const config_space space = list_space();
    CHECK(loaded(space, {}, runtime_layer({{"node[0]/port", "1"}, {"node[0]/tag[2]", "a"}}), argv_layer({"--cluster-node-0-port=9"})) == "loaded node[0]/port=9 node[0]/tag[0]=a");
    CHECK(loaded(space, {}, runtime_layer({{"node[0]/tag[2]", "a"}}), argv_layer({"--cluster-node-0-tag[1]=z"})) == "loaded node[0]/tag[0]=z node[0]/tag[1]=a");
    CHECK(loaded(space, {}, runtime_layer({{"node[0]/tag[2]", "a"}, {"node[0]/tag[5]", "b"}}), argv_layer({"--cluster-node-0-tag[5]=z"})) == "loaded node[0]/tag[0]=a node[0]/tag[1]=z");
    CHECK(loaded(space, {}, runtime_layer(node_two), argv_layer({"--cluster-node-0-tag[5]=c"}), argv_layer({"--cluster-node-0-tag[5]=d"})) ==
          "loaded node[0]/label=L node[0]/tag[0]=a node[0]/tag[1]=b node[0]/tag[2]=d");
    CHECK(loaded(space, {}, runtime_layer({{"server/node[0]/tag", "a"}, {"server[0]/user", "h"}, {"server[1]/user", "i"}}), argv_layer({"--cluster-server-node-0-tag[5]=z"})) ==
          "loaded server[0]/node[0]/tag[0]=a server[0]/node[0]/tag[1]=z server[0]/user=h server[1]/node[0]/tag[0]=a server[1]/node[0]/tag[1]=z server[1]/user=i");
}

TEST_CASE("a reference reads the closed list", "[schema][leaf_list][reference]")
{
    CHECK(stacked(values{{"node[0]/label", "${rel:tag[0]}"}, {"node[0]/tag[3]", "x"}}) == "loaded node[0]/label=x node[0]/tag[0]=x");
    CHECK(stacked(values{{"node[0]/label", "${rel:tag[3]}"}, {"node[0]/tag[3]", "x"}}).starts_with("unresolved_token: "));
}

// Two servers must not load one value (docs/api-using.md, "Keying model: primary key, uniqueness, strains").
TEST_CASE("a unique field that reads a list is compared as the closed list gives it", "[schema][leaf_list][unique]")
{
    const std::string  duplicate = "layering_violation: unique field 'user'";
    const load_options options{.selection = "a"};
    CHECK(loaded(list_space(), options, runtime_layer({{"server/a/user", "v"}, {"server/b/user", "${rel:tag[0]}"}, {"server/b/tag[3]", "v"}})).starts_with(duplicate));
    CHECK(loaded(list_space(), options, runtime_layer({{"server/a/user", "v"}, {"server/b/user", "${abs:cluster/tag[1]}"}, {"tag[3]", "u"}, {"tag[5]", "v"}})).starts_with(duplicate));
    CHECK(loaded(list_space(), options, runtime_layer({{"server/a/user", "v"}, {"server/b/user", "${abs:cluster/tag[1]}"}, {"tag[1]", "v"}, {"tag[0]", "u"}, {"tag[5]", "w"}})).starts_with(duplicate));
}
