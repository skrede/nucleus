#include "schema/leaf_list_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/schema.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <utility>

using namespace nucleus;
using namespace nucleus::leaf_list_test;

namespace {

std::string two_forms(const std::string &first, const std::string &second, const std::string &list)
{
    return "layering_violation: source 'stack[0]': entries '" + first + "' and '" + second + "' address repeated field '" + list +
            "' in two forms; one layer uses one form for a list: explicit ordinals or plain entries";
}

std::string stacked(const config_space &space, const values &content)
{
    return loaded(space, {}, source_handle(runtime_source(content)));
}

// One layer gives the list with an ordinal and plainly, in either order. `given` comes before both, such as the identifier of the element.
void check_refused(const config_space &space, const std::string &list, const values &given = {})
{
    for(const std::string ordinal : {"[0]", "[2]"})
        for(const auto &[first, second] : {std::pair{list + ordinal, list}, std::pair{list, list + ordinal}})
        {
            CAPTURE(first, second);
            values content = given;
            content.insert(content.end(), {{first, "a"}, {second, "b"}});
            CHECK(stacked(space, content) == two_forms(first, second, list));
        }
}

constexpr merge_mode keyed_modes[] = {merge_mode::unite, merge_mode::replace_by_key};

}

// docs/keyed-composition.md, "Merge modes": one layer uses one form for a list.
TEST_CASE("one layer that gives a leaf list with ordinals and plainly is refused", "[schema][leaf_list]")
{
    for(const std::string list : {"top", "cluster/tag", "cluster/node[0]/tag", "cluster/node[3]/tag"})
        check_refused(list_space(), list);
}

TEST_CASE("the two forms of a leaf list are refused inside a server, named by its key, by ordinal or not at all", "[schema][leaf_list][strain]")
{
    for(const std::string server : {"cluster/server/a", "cluster/server[0]", "cluster/server"})
        for(const std::string list : {"/tag", "/node[1]/tag", "/route[0]/hop"})
            check_refused(list_space(), server + list);
}

TEST_CASE("the two forms of a leaf list are refused inside an element merged by key", "[schema][leaf_list][keyed]")
{
    for(const merge_mode mode : keyed_modes)
        for(const std::string server : {"cluster/server/a", "cluster/server[0]", "cluster/server"})
            for(const std::string list : {"/route[0]/hop", "/route[0]/leg[1]/stop"})
                check_refused(list_space(mode), server + list, {{server + "/route[0]/id", "x"}});
}

TEST_CASE("the two forms of a leaf list are refused in an element that plain entries give", "[schema][leaf_list][keyed][flat]")
{
    const std::string route = "cluster/server/route/";
    for(const merge_mode mode : keyed_modes)
    {
        CHECK(stacked(list_space(mode), {{route + "id", "x"}, {route + "hop", "a"}, {route + "hop[1]", "b"}}) == two_forms(route + "hop", route + "hop[1]", "cluster/server/route[0]/hop"));
        CHECK(stacked(list_space(mode), {{route + "id", "x"}, {route + "id", "y"}, {route + "hop[0]", "a"}, {route + "hop", "b"}}) ==
              two_forms(route + "hop[0]", route + "hop", "cluster/server/route[1]/hop"));
    }
}

TEST_CASE("flags that give a leaf list in two forms are refused, an override included", "[schema][leaf_list][argv]")
{
    const config_space space = list_space();
    CHECK(loaded(space, {}, argv_layer({"--cluster-tag[0]=a", "--cluster-tag=b"})) == two_forms("cluster/tag[0]", "cluster/tag", "cluster/tag"));
    const std::string refused = loaded(space, {}, runtime_layer({{"node[0]/label", "L"}}), argv_layer({"--cluster-node[0]-tag=a", "--cluster-node-0-tag[0]=b"}));
    CHECK(refused.starts_with("layering_violation: source 'stack[1]': entries 'cluster/node[0]/tag' and 'cluster/node/0/tag[0]' address repeated field 'cluster/node[0]/tag' in two forms"));
}

// The forms with and without the name of the instance give one list, which is refused whatever its ordinals (docs/api-using.md, the
// keying model).
TEST_CASE("one flat layer that gives a leaf list through the instance and without naming it is refused in any form", "[schema][leaf_list][strain]")
{
    const std::string twice = "layering_violation: source 'stack[0]' gives 'cluster/server/tag' twice: through the instance 'a' and without naming it";
    for(const auto &[own, unnamed] : {std::pair{"tag[1]", "tag"}, std::pair{"tag", "tag[1]"}, std::pair{"tag[0]", "tag[1]"}, std::pair{"tag", "tag"}})
    {
        CHECK(loaded(list_space(), {}, runtime_layer({{std::string("server/a/") + own, "x"}, {std::string("server/") + unnamed, "y"}})) == twice);
        CHECK(loaded(list_space(), {}, runtime_layer({{std::string("server/") + unnamed, "y"}, {std::string("server/a/") + own, "x"}})) == twice);
    }
}

TEST_CASE("two layers, and the lists of two instances, may differ in form", "[schema][leaf_list]")
{
    const config_space space = list_space();
    CHECK(loaded(space, {}, runtime_layer({{"tag[0]", "a"}, {"tag[1]", "b"}}), runtime_layer({{"tag", "z"}})) == "loaded tag[0]=z");
    CHECK(loaded(space, {}, runtime_layer({{"tag", "a"}}), runtime_layer({{"tag[0]", "z"}})) == "loaded tag[0]=z");
    CHECK(loaded(space, {}, runtime_layer({{"node[0]/tag[0]", "a"}, {"node[1]/tag", "b"}, {"tag", "c"}})) == "loaded node[0]/tag[0]=a node[1]/tag[0]=b tag[0]=c");
    CHECK(loaded(list_space(merge_mode::unite), {}, runtime_layer({{"server/route[0]/id", "x"}, {"server/route[0]/hop[0]", "a"}, {"server/route[1]/id", "y"}, {"server/route[1]/hop", "b"}})) ==
          "loaded route[0]/hop[0]=a route[0]/id=x route[1]/hop[0]=b route[1]/id=y");
}

TEST_CASE("one form for a whole list loads each of its elements", "[schema][leaf_list]")
{
    const config_space space = list_space();
    CHECK(loaded(space, {}, runtime_layer({{"tag", "a"}, {"tag", "b"}})) == "loaded tag[0]=a tag[1]=b");
    CHECK(loaded(space, {}, runtime_layer({{"tag[0]", "a"}, {"tag[1]", "b"}})) == "loaded tag[0]=a tag[1]=b");
}
