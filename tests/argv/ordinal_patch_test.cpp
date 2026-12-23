#include "argv/plain_ordinal_test_support.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::plain_ordinal_test;

namespace {

const values one_route{{"server/a/name", "a"}, {"server/a/route[0]/port", "80"}, {"server/a/route[0]/method", "get"}};
const values nested_route{{"server/a/name", "a"}, {"server/a/route[0]/port", "80"}, {"server/a/route[0]/method", "get"}, {"server/a/route[0]/hop[0]/via", "v"}};

// The base, the flags above it and the layer above both.
std::string patched(const config_space &space, values base, std::vector<std::string> flags, values above)
{
    return loaded(space, {}, runtime_layer(std::move(base)), argv_layer(std::move(flags)), runtime_layer(std::move(above)));
}

}

// An override ranks like its layer, and a higher layer replaces the innermost instance it addresses whole
// (docs/keyed-composition.md, "Primary-keyed containers without a merge mode").
TEST_CASE("an override below the layer that replaced a route of the selected instance is dropped", "[argv][ordinal]")
{
    for(const strain_scope_policy scope : policies)
        CHECK(loaded(ordinal_space(), {.scope = scope}, runtime_layer(one_route), argv_layer({"--cluster-server-route-0-method=patch"}), runtime_layer({{"server/route[0]/port", "20"}})) ==
              "loaded name=a route[0]/port=20");
}

TEST_CASE("an override below the layer that replaced a plain instance is dropped", "[argv][ordinal]")
{
    CHECK(patched(ordinal_space(), {{"node[0]/label", "L"}, {"node[0]/port", "1"}}, {"--cluster-node-0-label=x"}, {{"node[0]/port", "20"}}) == "loaded node[0]/port=20");
}

TEST_CASE("an override below the layer that replaced an element merged by key is dropped", "[argv][ordinal]")
{
    const config_space space = ordinal_space(merge_mode::replace_by_key);
    const values       above{{"server/route[0]/id", "x"}, {"server/route[0]/port", "20"}};
    CHECK(patched(space, {{"server/a/name", "a"}, {"server/a/route[0]/id", "x"}, {"server/a/route[0]/method", "get"}}, {"--cluster-server-route-0-method=patch"}, above) ==
          "loaded name=a route[0]/id=x route[0]/port=20");
    CHECK(patched(space, {{"server/route[0]/id", "x"}, {"server/route[0]/method", "get"}}, {"--cluster-server-route-0-method=patch"}, above) == "loaded route[0]/id=x route[0]/port=20");
}

TEST_CASE("an override of an instance that no layer above replaced patches one field", "[argv][ordinal]")
{
    const std::vector<std::string> flags{"--cluster-server-route-0-method=patch"};
    CHECK(patched(ordinal_space(), one_route, flags, {}) == "loaded name=a route[0]/method=patch route[0]/port=80");
    CHECK(patched(ordinal_space(), one_route, flags, {{"server/route[1]/port", "20"}}) == "loaded name=a route[0]/method=patch route[0]/port=80 route[1]/port=20");
    CHECK(patched(ordinal_space(), one_route, {flags.front(), "--cluster-server-route-0-method=put"}, {}) == "loaded name=a route[0]/method=put route[0]/port=80");
}

TEST_CASE("a replaced nested instance takes only the overrides inside it", "[argv][ordinal]")
{
    CHECK(patched(ordinal_space(), nested_route, {"--cluster-server-route-0-method=patch", "--cluster-server-route-0-hop-0-via=x"}, {{"server/route[0]/hop[0]/via", "w"}}) ==
          "loaded name=a route[0]/hop[0]/via=w route[0]/method=patch route[0]/port=80");
}

// A repeated leaf is replaced as its whole list and is no instance (docs/api-using.md, "Repeated elements").
TEST_CASE("a replaced leaf list leaves an override of its instance alone", "[argv][ordinal]")
{
    CHECK(patched(ordinal_space(), {{"node[0]/port", "1"}, {"node[0]/tag", "p"}}, {"--cluster-node-0-port=9"}, {{"node[0]/tag", "q"}}) == "loaded node[0]/port=9 node[0]/tag[0]=q");
}

TEST_CASE("an override counts the instances of the selected strain as they load", "[argv][ordinal]")
{
    CHECK(patched(ordinal_space(), {{"server/a/route[1]/port", "1"}, {"server/a/route[2]/port", "2"}}, {"--cluster-server-route-0-method=x"}, {{"server/route[1]/port", "7"}}) ==
          "loaded route[0]/port=7 route[1]/port=2");
    CHECK(patched(ordinal_space(), {{"server/a/route[1]/port", "1"}, {"server/a/route[2]/port", "2"}}, {"--cluster-server-route-1-method=x"}, {{"server/route[1]/port", "7"}}) ==
          "loaded route[0]/port=7 route[1]/method=x route[1]/port=2");
}

TEST_CASE("an override of a slot whose enclosing instance was replaced is dropped", "[argv][ordinal]")
{
    CHECK(patched(ordinal_space(), {{"node[0]/hop[1]/via", "v"}}, {"--cluster-node-0-hop-1-via=x"}, {{"node[0]/label", "N"}}) == "loaded node[0]/label=N");
    CHECK(patched(ordinal_space(), nested_route, {"--cluster-server-route-0-hop-0-via=x"}, {{"server/route[0]/port", "20"}}) == "loaded name=a route[0]/port=20");
}

// docs/cli-grammar.md, "argv is override-only for collections".
TEST_CASE("an override of an ordinal that no instance has is refused", "[argv][ordinal]")
{
    const std::string base = "schema_violation: argv ordinal 7 for 'cluster/server/route' is out of range: 2 instance(s) exist";
    CHECK(patched(ordinal_space(), {{"server/a/route[0]/port", "1"}, {"server/a/route[1]/port", "2"}}, {"--cluster-server-route-7-method=x"}, {}).starts_with(base));
    CHECK(patched(ordinal_space(), {{"node[0]/label", "L"}}, {"--cluster-node-0-hop-1-via=x"}, {}).starts_with("schema_violation: argv ordinal 1 for 'cluster/node[0]/hop' is out of range"));
}

// Two servers must not load one value (docs/api-using.md, "Keying model: primary key, uniqueness, strains"), and what a server
// that is not selected would load follows the same rules.
TEST_CASE("comparing a unique field applies the overrides that a load would apply", "[argv][ordinal][unique]")
{
    const values      superseded{{"server/a/user", "${rel:route[0]/method}"}, {"server/a/route[0]/method", "get"}, {"server/b/user", "patch"}};
    const values      applied{{"server/a/user", "${rel:route[0]/method}"}, {"server/a/route[0]/method", "get"}, {"server/b/user", "patch"}, {"node[0]/port", "1"}};
    const std::string patch = "--cluster-server-route-0-method=patch";
    CHECK(loaded(ordinal_space(), {.selection = "b"}, runtime_layer(superseded), argv_layer({patch}), runtime_layer({{"server/route[0]/port", "20"}})) == "loaded route[0]/port=20 user=patch");
    CHECK(loaded(ordinal_space(), {.selection = "a"}, runtime_layer(applied), argv_layer({"--cluster-node-0-hop-1-via=x", patch}), runtime_layer({{"node[0]/label", "N"}}))
                  .starts_with("layering_violation: unique field 'user'"));
}

// Content that names no instance reaches every instance named by ordinal, and so does an override of it (docs/api-using.md, the
// ordinal instances).
TEST_CASE("an override that names no server applies in every server that holds the slot", "[argv][ordinal][inheritance]")
{
    const values base{{"server/route[0]/port", "1"}, {"server[0]/user", "h"}, {"server[1]/route[0]/port", "2"}, {"server[1]/route[2]/port", "3"}};
    CHECK(patched(ordinal_space(), base, {"--cluster-server-route-0-port=5"}, {}) == "loaded server[0]/route[0]/port=5 server[0]/user=h server[1]/route[0]/port=5 server[1]/route[2]/port=3");
    CHECK(patched(ordinal_space(), base, {"--cluster-server-route-2-port=5"}, {}) == "loaded server[0]/route[0]/port=1 server[0]/user=h server[1]/route[0]/port=2 server[1]/route[2]/port=5");
    CHECK(patched(ordinal_space(), base, {"--cluster-server-route-3-port=5"}, {}).starts_with("schema_violation: argv ordinal 3 for 'cluster/server/route' is out of range: 2 instance(s) exist"));
    CHECK(patched(ordinal_space(), {{"server[0]/route[0]/port", "1"}}, {"--cluster-server-route-0-port=5"}, {}) == "loaded server[0]/route[0]/port=5");
}

TEST_CASE("an override that names no server spares the server whose slot a higher layer gives", "[argv][ordinal][inheritance]")
{
    const values base{{"server/route[0]/port", "1"}, {"server/route[0]/hop[1]/via", "v"}, {"server[0]/user", "h"}, {"server[1]/user", "i"}};
    CHECK(patched(ordinal_space(), base, {"--cluster-server-route-0-port=5"}, {{"server[0]/route[0]/method", "m"}}) ==
          "loaded server[0]/route[0]/method=m server[0]/user=h server[1]/route[0]/hop[1]/via=v server[1]/route[0]/port=5 server[1]/user=i");
    CHECK(patched(ordinal_space(), base, {"--cluster-server-route-0-hop-1-via=x"}, {{"server/route[0]/method", "m"}}) ==
          "loaded server[0]/route[0]/method=m server[0]/user=h server[1]/route[0]/method=m server[1]/user=i");
}

TEST_CASE("an override of one server wins over one of the same layer that names none", "[argv][ordinal][inheritance]")
{
    const values      base{{"server/route[0]/port", "1"}, {"server[0]/user", "h"}, {"server[1]/user", "i"}};
    const std::string own     = "--cluster-server[0]-route-0-port=6";
    const std::string unnamed = "--cluster-server-route-0-port=5";
    for(const std::vector<std::string> &flags : {std::vector{own, unnamed}, std::vector{unnamed, own}})
        CHECK(patched(ordinal_space(), base, flags, {}) == "loaded server[0]/route[0]/port=6 server[0]/user=h server[1]/route[0]/port=5 server[1]/user=i");
    CHECK(loaded(ordinal_space(), {}, runtime_layer(base), argv_layer({own}), argv_layer({unnamed})) == "loaded server[0]/route[0]/port=5 server[0]/user=h server[1]/route[0]/port=5 server[1]/user=i");
}

TEST_CASE("an override that names no server patches the routes that each server merged by key", "[argv][ordinal][inheritance]")
{
    const values base{{"server/route[0]/id", "x"}, {"server[0]/route[0]/id", "y"}, {"server[1]/user", "i"}};
    CHECK(patched(ordinal_space(merge_mode::replace_by_key), base, {"--cluster-server-route-1-port=5"}, {}) ==
          "loaded server[0]/route[0]/id=x server[0]/route[1]/id=y server[0]/route[1]/port=5 server[1]/route[0]/id=x server[1]/user=i");
}
