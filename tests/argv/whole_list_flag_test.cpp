#include "argv/override_ordinal_test_support.h"

#include "schema/leaf_list_test_support.h"

#include "known_failing/load_test_support.h"

#include "nucleus/strain_scope.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>

using namespace nucleus;
using namespace nucleus::override_ordinal_test;

namespace {

const std::string first  = "--cluster-node-0-tag=";
const std::string shared = "--cluster-server-node-0-tag=";
const std::string second = "--cluster-server-node-1-tag=";

const values tagged{{"node[0]/label", "L"}, {"node[0]/tag", "a"}, {"node[0]/tag", "b"}};
const values untagged{{"node[0]/label", "L"}};

// With `a` selected the nodes were written at 2 and 4 and load at 0 and 1.
const values closed_up{{"server/a/node[2]/port", "2"}, {"server/a/node[4]/port", "4"}, {"server/a/node[4]/tag", "m0"}, {"server/a/node[4]/tag", "m1"}, {"server/a/node[4]/tag", "m2"}};

const load_options select_a{.selection = "a", .scope = plain_ordinal_test::until_next};

void check_either_order(const values &below, const std::string &one, const std::string &other, const std::string &result, const load_options &options = {})
{
    CAPTURE(one, other);
    CHECK(patched(below, {one, other}, {}, options) == result);
    CHECK(patched(below, {other, one}, {}, options) == result);
}

void check_two_forms(const values &below, const std::string &one, const std::string &other)
{
    CAPTURE(one, other);
    for(const auto &flags : {std::vector{one, other}, std::vector{other, one}})
    {
        const std::string result = patched(below, flags);
        CAPTURE(result);
        CHECK(result.starts_with("layering_violation: source 'stack[1]': entries '"));
        CHECK(result.find("in two forms") != std::string::npos);
    }
}

std::string of_routes(merge_mode mode, const values &below, const std::vector<std::string> &flags)
{
    return loaded(leaf_list_test::list_space(mode), {}, runtime_layer(below), argv_layer(flags));
}

// Flags that a host returns as one document.
std::string of_document(const std::vector<std::string> &flags)
{
    load_options options   = select_a;
    options.document_paths = {"flags"};
    options.make_document  = [&flags](const std::string &)
    { return argv_layer(flags); };
    return loaded(node_space(), options);
}

}

TEST_CASE("a plain flag behind a plain ordinal gives the whole list", "[argv][ordinal][leaf_list]")
{
    for(const values &below : {tagged, untagged})
    {
        CHECK(patched(below, {first + "y"}) == "loaded node[0]/label=L node[0]/tag[0]=y");
        CHECK(patched(below, {first + "y", first + "z"}) == "loaded node[0]/label=L node[0]/tag[0]=y node[0]/tag[1]=z");
        CHECK(patched(below, {first + "y", first + "z", first + "x"}) == "loaded node[0]/label=L node[0]/tag[0]=y node[0]/tag[1]=z node[0]/tag[2]=x");
    }
}

TEST_CASE("a plain flag for the list of a missing instance is out of range", "[argv][ordinal][leaf_list]")
{
    CHECK(patched(tagged, {"--cluster-node-3-tag=y"}) == "schema_violation: argv ordinal 3 for 'cluster/node' is out of range: 1 instance(s) exist; out of range");
}

TEST_CASE("a plain flag gives the list of an inner instance", "[argv][ordinal][leaf_list]")
{
    const anchor       cluster = anchor::keyspace("cluster");
    const anchor       node    = anchor::keyspace("cluster/node");
    const config_space space   = known_failing::sealed_space({element("cluster", anchor::root()), repeated_element("node", cluster), repeated_element("way", node), repeated_element("tag", anchor::keyspace("cluster/node/way"))});
    const values       below{{"node[0]/way[0]/tag", "a"}, {"node[0]/way[1]/tag", "b"}, {"node[0]/way[1]/tag", "c"}};
    const auto         inner = [&](const std::vector<std::string> &flags)
    { return loaded(space, {}, runtime_layer(below), argv_layer(flags)); };
    CHECK(inner({"--cluster-node-0-way-1-tag=y"}) == "loaded node[0]/way[0]/tag[0]=a node[0]/way[1]/tag[0]=y");
    CHECK(inner({"--cluster-node-0-way-1-tag=y", "--cluster-node-0-way[1]-tag=z"}) == "loaded node[0]/way[0]/tag[0]=a node[0]/way[1]/tag[0]=z node[0]/way[1]/tag[1]=y");
}

TEST_CASE("a list given through both spellings of one instance keeps every value", "[argv][ordinal][leaf_list][strain]")
{
    const std::string open = "loaded node[0]/label=L node[0]/tag[0]=z node[0]/tag[1]=y";
    check_either_order(tagged, "--cluster-node[0]-tag=z", first + "y", open);
    check_either_order(untagged, "--cluster-node[0]-tag=z", first + "y", open);
    check_either_order(closed_up, "--cluster-server-node[2]-tag=b", shared + "y",
                       "loaded node[0]/port=2 node[0]/tag[0]=b node[0]/tag[1]=y node[1]/port=4 node[1]/tag[0]=m0 node[1]/tag[1]=m1 node[1]/tag[2]=m2");
    check_either_order(closed_up, "--cluster-server-node[4]-tag=b", second + "y", "loaded node[0]/port=2 node[1]/port=4 node[1]/tag[0]=b node[1]/tag[1]=y");
    check_either_order(closed_up, "--cluster-server-a-node[4]-tag=b", second + "y", "loaded node[0]/port=2 node[1]/port=4 node[1]/tag[0]=b node[1]/tag[1]=y", select_a);
}

TEST_CASE("a layer that spells a list with and without ordinals is refused", "[argv][ordinal][leaf_list][strain]")
{
    for(const std::string explicit_one : {"--cluster-node-0-tag[1]=z", "--cluster-node[0]-tag[1]=z", "--cluster-node[0]-tag[0]=z"})
        check_two_forms(tagged, first + "y", explicit_one);
    for(const std::string ordinal : {"0", "1", "4294967295"})
        check_two_forms(closed_up, second + "y", "--cluster-server-node[4]-tag[" + ordinal + "]=z");
    CHECK(patched(closed_up, {"--cluster-server-node[4]-tag[1]=z", second + "y"}) ==
          "layering_violation: source 'stack[1]': entries 'cluster/server/node[4]/tag[1]' and 'cluster/server/node/1/tag' address repeated field "
          "'cluster/server/node[4]/tag' in two forms; one layer uses one form for a list: explicit ordinals or plain entries");
}

TEST_CASE("the highest layer of flags that gives a list replaces it", "[argv][ordinal][leaf_list]")
{
    const auto stacked = [](const std::vector<std::string> &lower, const std::vector<std::string> &higher)
    { return loaded(node_space(), {}, runtime_layer(tagged), argv_layer(lower), argv_layer(higher)); };
    const std::string labeled = "loaded node[0]/label=L ";
    CHECK(stacked({first + "x", first + "w"}, {first + "y"}) == labeled + "node[0]/tag[0]=y");
    CHECK(stacked({first + "x", first + "w"}, {"--cluster-node-0-tag[1]=y"}) == labeled + "node[0]/tag[0]=x node[0]/tag[1]=y");
    CHECK(stacked({"--cluster-node-0-tag[5]=x"}, {first + "y"}) == labeled + "node[0]/tag[0]=y");
}

TEST_CASE("a layer above the flags keeps its values", "[argv][ordinal][leaf_list]")
{
    const std::vector<std::string> both{"--cluster-node[0]-tag=x", first + "y"};
    CHECK(patched(tagged, {first + "y"}, {{"node[0]/port", "9"}}) == "loaded node[0]/port=9");
    CHECK(patched(tagged, both, {{"node[0]/tag", "9"}}) == "loaded node[0]/label=L node[0]/tag[0]=9");
    CHECK(patched(tagged, both, {{"node[0]/tag[1]", "9"}}) == "loaded node[0]/label=L node[0]/tag[0]=x node[0]/tag[1]=9");
    CHECK(patched(closed_up, {"--cluster-server-node[4]-tag=b", second + "y"}, {{"server/node[4]/tag[2]", "9"}}) == "loaded node[0]/port=2 node[1]/port=4 node[1]/tag[0]=b node[1]/tag[1]=y node[1]/tag[2]=9");
}

// docs/api-using.md, "The own value of an instance wins within a layer".
TEST_CASE("a plain flag that names no server gives each its list", "[argv][ordinal][leaf_list][inheritance]")
{
    const values      below{{"server[0]/node[0]/tag", "a"}, {"server[0]/node[0]/tag", "b"}, {"server[1]/node[0]/port", "1"}, {"server[2]/user", "u"}};
    const std::string start = "loaded server[0]/node[0]/tag[0]=y server[1]/node[0]/port=1 server[1]/node[0]/tag[0]=";
    CHECK(patched(below, {shared + "y"}) == start + "y server[2]/user=u");
    check_either_order(below, shared + "y", "--cluster-server[1]-node-0-tag=z", start + "z server[2]/user=u");
    check_either_order(below, shared + "y", "--cluster-server[1]-node[0]-tag=z", start + "z server[2]/user=u");
}

TEST_CASE("a plain flag appends to a list of its layer that an element merged by key holds", "[argv][ordinal][leaf_list][keyed]")
{
    const std::string hop = "--cluster-server-route-0-hop=";
    for(const merge_mode mode : {merge_mode::unite, merge_mode::replace_by_key})
    {
        CHECK(of_routes(mode, {{"server/route[0]/id", "x"}, {"server/route[0]/hop", "a"}, {"server/route[0]/hop", "b"}}, {hop + "w"}) == "loaded route[0]/hop[0]=w route[0]/id=x");
        CHECK(of_routes(mode, {}, {hop + "w", "--cluster-server-route[3]-id=x", "--cluster-server-route[3]-hop=a", hop + "v"}) == "loaded route[0]/hop[0]=a route[0]/hop[1]=w route[0]/hop[2]=v route[0]/id=x");
    }
}

// docs/keyed-composition.md, "Flat sources": what a document gives without naming the instance is inherited.
TEST_CASE("a plain flag in a document applies on top of the list that the instance gives", "[argv][ordinal][leaf_list][inheritance]")
{
    const std::string own = "--cluster-server-a-node[0]-tag=";
    CHECK(of_document({"--cluster-server-a-host=h", "--cluster-server-node[0]-tag=x", shared + "y"}) == "loaded host=h node[0]/tag[0]=x node[0]/tag[1]=y");
    CHECK(of_document({"--cluster-server-a-node[0]-port=1", "--cluster-server-node[0]-tag=x", shared + "y"}) == "loaded node[0]/port=1 node[0]/tag[0]=y");
    CHECK(of_document({own + "x", shared + "y"}) == "loaded node[0]/tag[0]=x node[0]/tag[1]=y");
    CHECK(of_document({own + "x", "--cluster-server-node[0]-tag=p", "--cluster-server-node[0]-tag=q", shared + "y", shared + "z"}) == "loaded node[0]/tag[0]=x node[0]/tag[1]=y node[0]/tag[2]=z");
}

// docs/api-using.md, the keying model: a value of an unselected server that does not resolve is left out of the comparison.
TEST_CASE("comparing a unique field reads the list that plain flags give", "[argv][ordinal][leaf_list][unique]")
{
    const values below{{"server/a/user", "1"}, {"server/a/node[0]/tag", "x"}, {"server/b/user", "${rel:node[0]/tag[1]}"}, {"server/b/node[2]/tag", "x"}, {"server/b/node[2]/tag", "1"}};
    CHECK(patched(below, {shared + "p"}, {}, select_a) == "loaded node[0]/tag[0]=p user=1");
    CHECK(patched(below, {shared + "p", shared + "1"}, {}, select_a) == "layering_violation: unique field 'user' in container 'cluster/server' has duplicate value '1' across instances: 'a', 'b'");
}
