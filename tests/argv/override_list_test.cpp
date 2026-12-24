#include "argv/override_ordinal_test_support.h"

#include "schema/leaf_list_test_support.h"

#include "nucleus/strain_scope.h"

#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::override_ordinal_test;

namespace {

const values three{{"node[0]/tag", "a"}, {"node[0]/tag", "b"}, {"node[0]/tag", "c"}};
const values two{{"node[0]/tag", "a"}, {"node[0]/tag", "b"}};
const values nodes{{"server/a/node[2]/tag", "l0"}, {"server/a/node[4]/tag", "m0"}, {"server/a/node[4]/tag", "m1"}, {"server/a/node[4]/tag", "m2"}};

void check_either_order(const values &below, const std::string &one, const std::string &other, const std::string &result)
{
    CHECK(patched(below, {one, other}) == result);
    CHECK(patched(below, {other, one}) == result);
}

std::string of_routes(const values &below, const std::vector<std::string> &flags)
{
    return loaded(leaf_list_test::list_space(merge_mode::replace_by_key), {}, runtime_layer(below), argv_layer(flags));
}

// `a` states `1`, and `b` reads the second tag of the list at `list`, which is `1` until the flags replace it.
std::string compared(const std::string &list, const std::string &reference, const std::vector<std::string> &flags, strain_scope_policy scope = plain_ordinal_test::until_next)
{
    const values below{{"node[1]/tag", "m"}, {"server/a/node[0]/tag", "x"}, {"server/a/node[0]/tag", "y"}, {"server/a/user", "1"}, {list, "x"}, {list, "1"}, {"server/b/user", reference}};
    return patched(below, flags, {}, {.selection = "a", .scope = scope});
}

}

// docs/keyed-composition.md, "The three modes": ordinals from 0 without a gap give the list whole, and any other set addresses single elements.
TEST_CASE("a flag behind a plain ordinal gives a list whole by ordinals that run from zero", "[argv][ordinal][leaf_list]")
{
    CHECK(patched(three, {"--cluster-node-0-tag[0]=p"}) == "loaded node[0]/tag[0]=p");
    CHECK(patched(three, {"--cluster-node-0-tag[1]=p"}) == "loaded node[0]/tag[0]=a node[0]/tag[1]=p node[0]/tag[2]=c");
    CHECK(patched(two, {"--cluster-node-0-tag[0]=p"}, {{"node[0]/tag[3]", "z"}}) == "loaded node[0]/tag[0]=p node[0]/tag[1]=z");
    CHECK(patched(two, {"--cluster-node-0-tag[0]=p"}, {{"node[0]/tag[0]", "z"}}) == "loaded node[0]/tag[0]=z");
}

TEST_CASE("the flags of a layer give one list together, however they spell the instance around it", "[argv][ordinal][leaf_list]")
{
    check_either_order(three, "--cluster-node-0-tag[0]=p", "--cluster-node[0]-tag[1]=q", "loaded node[0]/tag[0]=p node[0]/tag[1]=q");
    check_either_order(three, "--cluster-node-0-tag[2]=p", "--cluster-node[0]-tag[0]=q", "loaded node[0]/tag[0]=q node[0]/tag[1]=b node[0]/tag[2]=p");
}

TEST_CASE("each layer of flags is judged by itself", "[argv][ordinal][leaf_list]")
{
    const auto stacked = [](const auto &...flags)
    { return loaded(node_space(), {}, runtime_layer(three), argv_layer({flags})...); };
    CHECK(stacked("--cluster-node-0-tag[1]=p", "--cluster-node-0-tag[0]=q") == "loaded node[0]/tag[0]=q");
    CHECK(stacked("--cluster-node-0-tag[0]=p", "--cluster-node-0-tag[1]=q") == "loaded node[0]/tag[0]=p node[0]/tag[1]=q");
    CHECK(stacked("--cluster-node-0-tag[1]=p", "--cluster-node[0]-tag[0]=q") == "loaded node[0]/tag[0]=q");
    CHECK(stacked("--cluster-node-0-tag[0]=p", "--cluster-node-0-tag[1]=r", "--cluster-node-0-tag[0]=q") == "loaded node[0]/tag[0]=q");
}

// With `a` selected the nodes were written at 2 and 4, and `node[1]` adds one in front of them.
TEST_CASE("two lists whose paths read alike are judged apart", "[argv][ordinal][leaf_list][strain]")
{
    const values below{{"server/a/node[2]/tag", "l0"}, {"server/a/node[2]/tag", "l1"}, {"server/a/node[4]/tag", "m0"}, {"server/a/node[4]/tag", "m1"}};
    check_either_order(below, "--cluster-server-node-1-tag[1]=p", "--cluster-server-node[1]-tag[0]=q",
                       "loaded node[0]/tag[0]=q node[1]/tag[0]=l0 node[1]/tag[1]=p node[2]/tag[0]=m0 node[2]/tag[1]=m1");
}

TEST_CASE("one list whose paths differ is judged as one", "[argv][ordinal][leaf_list][strain]")
{
    check_either_order(nodes, "--cluster-server-node-1-tag[0]=p", "--cluster-server-node[4]-tag[1]=q", "loaded node[0]/tag[0]=l0 node[1]/tag[0]=p node[1]/tag[1]=q");
    check_either_order(nodes, "--cluster-server-node-1-tag[2]=p", "--cluster-server-node[4]-tag[0]=q", "loaded node[0]/tag[0]=l0 node[1]/tag[0]=q node[1]/tag[1]=m1 node[1]/tag[2]=p");
}

TEST_CASE("a flag for the list of one instance leaves that of another to its own flags", "[argv][ordinal][leaf_list]")
{
    const values below{{"node[0]/tag", "a"}, {"node[0]/tag", "b"}, {"node[1]/tag", "m0"}, {"node[1]/tag", "m1"}};
    check_either_order(below, "--cluster-node[0]-tag[0]=q", "--cluster-node-1-tag[3]=w", "loaded node[0]/tag[0]=q node[1]/tag[0]=m0 node[1]/tag[1]=m1 node[1]/tag[2]=w");
}

// docs/api-using.md, "The own value of an instance wins within a layer".
TEST_CASE("what a flag gives one server wins over what one gives them all", "[argv][ordinal][leaf_list][inheritance]")
{
    const values      below{{"server[0]/node[0]/port", "1"}};
    const std::string result = "loaded server[0]/node[0]/port=1 server[0]/node[0]/tag[0]=";
    check_either_order(below, "--cluster-server[0]-node[0]-tag[0]=3", "--cluster-server-node-0-tag[0]=2", result + "3");
    check_either_order(below, "--cluster-server[0]-node[0]-tag[1]=3", "--cluster-server-node-0-tag[0]=2", result + "2 server[0]/node[0]/tag[1]=3");
    check_either_order(below, "--cluster-server[0]-node[0]-tag[1]=3", "--cluster-server-node-0-tag[1]=2", result + "3");
    check_either_order(below, "--cluster-server[0]-node-0-tag[0]=42", "--cluster-server-node[0]-tag[2]=77", result + "42");
    CHECK(patched(below, {"--cluster-server-node-0-tag[0]=2", "--cluster-server-node-0-tag[0]=3"}) == result + "3");
    CHECK(patched(below, {"--cluster-server-node-0-tag[0]=3", "--cluster-server-node-0-tag[0]=2"}) == result + "2");
}

TEST_CASE("a list that the flags give all servers replaces the lower one of each", "[argv][ordinal][leaf_list][inheritance]")
{
    const values below{{"server[0]/node[0]/tag", "a"}, {"server[0]/node[0]/tag", "b"}, {"server[1]/node[0]/tag", "c"}, {"server[1]/node[0]/tag", "d"}, {"server[1]/node[0]/tag", "e"}};
    check_either_order(below, "--cluster-server-node-0-tag[0]=p", "--cluster-server-node[0]-tag[1]=q",
                       "loaded server[0]/node[0]/tag[0]=p server[0]/node[0]/tag[1]=q server[1]/node[0]/tag[0]=p server[1]/node[0]/tag[1]=q");
    check_either_order(below, "--cluster-server-node-0-tag[0]=p", "--cluster-server[1]-node[0]-tag[2]=q", "loaded server[0]/node[0]/tag[0]=p server[1]/node[0]/tag[0]=p server[1]/node[0]/tag[1]=q");
}

// docs/api-using.md, the table of the scope policies: a layer that the policy keeps out gives nothing.
TEST_CASE("a flag that names the selected instance counts for a list only where the scope admits it", "[argv][ordinal][leaf_list][strain]")
{
    const std::string own    = "--cluster-server-a-node[4]-tag[0]=q";
    const std::string first  = "loaded node[0]/tag[0]=l0 node[1]/tag[0]=";
    const auto        scoped = [&own](strain_scope_policy scope, const std::string &flag)
    { return patched(nodes, {own, flag}, {}, {.selection = "a", .scope = scope}); };
    for(const strain_scope_policy scope : plain_ordinal_test::policies)
    {
        const bool admitted = scope == plain_ordinal_test::until_next;
        CHECK(scoped(scope, "--cluster-server-node-1-tag[2]=p") == first + (admitted ? "q" : "m0") + " node[1]/tag[1]=m1 node[1]/tag[2]=p");
        CHECK(scoped(scope, "--cluster-server-node-1-tag[1]=p") == first + (admitted ? "q node[1]/tag[1]=p" : "m0 node[1]/tag[1]=p node[1]/tag[2]=m2"));
    }
}

TEST_CASE("the list of an element merged by key is given whole by a flag too", "[argv][ordinal][leaf_list][keyed]")
{
    const std::string plain = "--cluster-server-route-0-hop[0]=w";
    CHECK(of_routes({{"server/route[0]/id", "x"}, {"server/route[0]/hop", "a"}, {"server/route[0]/hop", "b"}}, {plain}) == "loaded route[0]/hop[0]=w route[0]/id=x");
    CHECK(of_routes({}, {"--cluster-server-route[0]-id=x", "--cluster-server-route[0]-hop[1]=q", plain}) == "loaded route[0]/hop[0]=w route[0]/hop[1]=q route[0]/id=x");
    CHECK(of_routes({{"server[0]/user", "u"}}, {"--cluster-server-route[0]-id=x", "--cluster-server-route[0]-hop[0]=a", "--cluster-server-route[0]-hop[1]=b", "--cluster-server[0]-route-0-hop[0]=w"}) ==
          "loaded server[0]/route[0]/hop[0]=w server[0]/route[0]/id=x server[0]/user=u");
}

TEST_CASE("a flag replaces a list that the selected instance only inherits", "[argv][ordinal][leaf_list][inheritance]")
{
    const values below{{"server/a/host", "h"}, {"server/node[1]/tag", "a"}, {"server/node[1]/tag", "b"}};
    CHECK(patched(below, {"--cluster-server-node-1-tag[0]=w"}) == "loaded host=h node[1]/tag[0]=w");
    CHECK(patched(below, {"--cluster-server-node-1-tag[1]=w"}) == "loaded host=h node[1]/tag[0]=a node[1]/tag[1]=w");
}

// docs/api-using.md, the keying model: a value of an unselected server that does not resolve is left out of the comparison.
TEST_CASE("comparing a unique field reads the list that the flags leave", "[argv][ordinal][leaf_list][unique]")
{
    const std::string loads   = " user=1";
    const std::string refused = "layering_violation: unique field 'user' in container 'cluster/server' has duplicate value '1' across instances: 'a', 'b'";
    const std::string own     = "server/b/node[0]/tag";
    const std::string rel     = "${rel:node[0]/tag[1]}";
    CHECK(compared(own, rel, {"--cluster-server-node-0-tag[0]=p"}).ends_with(loads));
    CHECK(compared(own, rel, {"--cluster-server-node-0-tag[0]=p", "--cluster-server-node-0-tag[1]=1"}) == refused);
    CHECK(compared(own, rel, {"--cluster-server-node[0]-tag[0]=p", "--cluster-server-node-0-tag[2]=q"}) == refused);
    CHECK(compared(own, rel, {"--cluster-server-b-node[0]-tag[0]=p", "--cluster-server-node-0-tag[2]=q"}) == refused);
    CHECK(compared(own, rel, {"--cluster-server-b-node[0]-tag[1]=1", "--cluster-server-node-0-tag[0]=q"}) == refused);
    for(const strain_scope_policy scope : plain_ordinal_test::policies)
    {
        const std::string result = compared(own, rel, {"--cluster-server-b-node[0]-tag[2]=q", "--cluster-server-node-0-tag[0]=p"}, scope);
        CHECK(result.ends_with(scope == plain_ordinal_test::until_next ? refused : loads));
    }
    for(const std::string flag : {"--cluster-node[0]-tag[0]=p", "--cluster-node-0-tag[0]=p"})
    {
        CHECK(compared("node[0]/tag", "${abs:cluster/node[0]/tag[1]}", {flag, "--cluster-node-1-tag[3]=w"}).ends_with(loads));
        CHECK(compared("node[0]/tag", "${abs:cluster/node[0]/tag[1]}", {flag, "--cluster-node[0]-tag[2]=q"}) == refused);
    }
}
