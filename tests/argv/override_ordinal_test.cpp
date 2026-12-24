#include "argv/override_ordinal_test_support.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::override_ordinal_test;

namespace {

const values one_way{{"server/a/node[0]/port", "1"}, {"server/a/node[0]/way[0]/port", "2"}};
const values spaced_nodes{{"server/a/node[2]/port", "1"}, {"server/a/node[4]/port", "2"}};
const values one_via{{"server/a/node[0]/port", "1"}, {"server/a/node[0]/way[0]/via", "v"}};

const std::string adds   = "--cluster-server-node-0-way[5]-via=w";
const std::string counts = "--cluster-server-node-0-way-1-via=x";

std::string selected(const std::string &server, values below, const std::vector<std::string> &flags)
{
    return loaded(node_space(), {.selection = server}, runtime_layer(std::move(below)), argv_layer(flags));
}

// The server `b` loads `text` from the reference, and `a`, which states that text, is refused beside it whichever of the two is selected
// (docs/api-using.md, "Keying model: primary key, uniqueness, strains").
void check_compared_as(values below, const std::vector<std::string> &flags, const std::string &reference, const std::string &text)
{
    CAPTURE(flags, reference);
    below.emplace_back("server/b/user", reference);
    CHECK(selected("b", below, flags).ends_with("user=" + text));
    below.emplace_back("server/a/user", text);
    for(const std::string server : {"a", "b"})
        CHECK(selected(server, below, flags) == "layering_violation: unique field 'user' in container 'cluster/server' has duplicate value '" + text + "' across instances: 'a', 'b'");
}

}

// docs/cli-grammar.md, "Ordinal segment rule": a bracketed ordinal counts as the layers wrote it, a plain one as the instances load.
TEST_CASE("a flag addresses one list element however it spells the instance around it", "[argv][ordinal][leaf_list]")
{
    const values one{{"node[0]/tag", "a"}};
    const values spaced{{"node[0]/tag[2]", "a"}, {"node[0]/tag[4]", "b"}};
    for(const std::string node : {"--cluster-node-0-", "--cluster-node[0]-"})
    {
        CAPTURE(node);
        CHECK(patched(one, {node + "tag[1]=p"}, {{"node[0]/tag[5]", "z"}}) == "loaded node[0]/tag[0]=a node[0]/tag[1]=p node[0]/tag[2]=z");
        CHECK(patched(spaced, {node + "tag[2]=z"}) == "loaded node[0]/tag[0]=z node[0]/tag[1]=b");
        CHECK(patched({{"node[0]/tag[2]", "a"}}, {node + "tag[1]=z"}) == "loaded node[0]/tag[0]=z node[0]/tag[1]=a");
    }
}

TEST_CASE("a container of the selected instance closes up with what an override adds", "[argv][ordinal][strain]")
{
    for(const std::string node : {"--cluster-server-node-0-", "--cluster-server-node[0]-"})
        CHECK(patched(one_way, {node + "way[5]-port=9"}).ends_with("node[0]/way[0]/port=2 node[0]/way[1]/port=9"));
    CHECK(patched(one_way, {"--cluster-server-node-0-way[5]-port=9"}) == "loaded node[0]/port=1 node[0]/way[0]/port=2 node[0]/way[1]/port=9");
}

TEST_CASE("a value of a flag below a higher layer that adds an instance is not lost", "[argv][ordinal][strain]")
{
    CHECK(patched(one_way, {"--cluster-server-node-0-way[1]-via=9"}, {{"server/node[0]/way[5]/port", "3"}}) ==
          "loaded node[0]/port=1 node[0]/way[0]/port=2 node[0]/way[1]/via=9 node[0]/way[2]/port=3");
}

TEST_CASE("a plain ordinal counts the instances as they load and a bracketed one as they were written", "[argv][ordinal][strain]")
{
    CHECK(patched(spaced_nodes, {"--cluster-server-node-1-port=9"}) == "loaded node[0]/port=1 node[1]/port=9");
    CHECK(patched(spaced_nodes, {"--cluster-server-node[4]-port=9"}) == "loaded node[0]/port=1 node[1]/port=9");
    CHECK(patched(spaced_nodes, {"--cluster-server-node-2-port=9"}).starts_with("schema_violation: argv ordinal 2 for 'cluster/server/node' is out of range: 2 instance(s) exist"));
    CHECK(patched(spaced_nodes, {"--cluster-server-node-1-tag[3]=t"}) == "loaded node[0]/port=1 node[1]/port=2 node[1]/tag[0]=t");
}

TEST_CASE("a bracketed ordinal beside a plain one names the instance that a layer wrote", "[argv][ordinal][strain]")
{
    const values      ways{{"server/a/node[0]/way[0]/port", "2"}, {"server/a/node[0]/way[3]/port", "3"}};
    const values      nodes{{"server/a/node[1]/way[0]/port", "1"}, {"server/a/node[2]/way[0]/port", "2"}};
    const std::string inner = "--cluster-server-node-0-way";
    const std::string outer = "--cluster-server-node";
    CHECK(patched(ways, {inner + "[3]-via=x"}) == "loaded node[0]/way[0]/port=2 node[0]/way[1]/port=3 node[0]/way[1]/via=x");
    CHECK(patched(ways, {inner + "[1]-via=x"}) == "loaded node[0]/way[0]/port=2 node[0]/way[1]/via=x node[0]/way[2]/port=3");
    CHECK(patched(nodes, {outer + "[1]-way-0-via=x"}) == "loaded node[0]/way[0]/port=1 node[0]/way[0]/via=x node[1]/way[0]/port=2");
    CHECK(patched(nodes, {outer + "-1-way-0-via=x"}) == "loaded node[0]/way[0]/port=1 node[1]/way[0]/port=2 node[1]/way[0]/via=x");
    CHECK(patched(nodes, {outer + "[0]-way-0-via=x"}).starts_with("schema_violation: argv ordinal 0 for 'cluster/server/node[0]/way' is out of range: 0 instance(s) exist"));
}

TEST_CASE("a reference reads what an override adds where it stands once the ordinals closed up", "[argv][ordinal][reference]")
{
    values below = one_way;
    below.emplace_back("server/a/host", "${rel:node[0]/way[1]/port}");
    CHECK(patched(below, {"--cluster-server-node-0-way[5]-port=9"}) == "loaded host=9 node[0]/port=1 node[0]/way[0]/port=2 node[0]/way[1]/port=9");
}

TEST_CASE("a plain ordinal counts an instance that another flag adds, whatever their order", "[argv][ordinal][strain]")
{
    const std::string result = "loaded node[0]/port=1 node[0]/way[0]/via=v node[0]/way[1]/via=";
    CHECK(patched(one_via, {adds, counts}) == result + "x");
    CHECK(patched(one_via, {counts, adds}) == result + "w");
    CHECK(loaded(node_space(), {}, runtime_layer(one_via), argv_layer({adds}), argv_layer({counts})) == result + "x");
    CHECK(loaded(node_space(), {}, runtime_layer(one_via), argv_layer({counts}), argv_layer({adds})) == result + "w");
    CHECK(patched(one_via, {counts}).starts_with("schema_violation: argv ordinal 1 for 'cluster/server/node[0]/way' is out of range: 1 instance(s) exist"));
}

TEST_CASE("a plain ordinal names an instance as it was written where the container keeps its gaps", "[argv][ordinal]")
{
    const values below{{"node[0]/way[5]/via", "v"}};
    CHECK(patched(below, {"--cluster-node-0-way-5-via=x"}) == "loaded node[0]/way[5]/via=x");
    CHECK(patched(below, {"--cluster-node-0-way-0-via=x"}).starts_with("schema_violation: argv ordinal 0 for 'cluster/node[0]/way' is out of range: 1 instance(s) exist"));
    for(const std::vector<std::string> &flags : {std::vector<std::string>{"--cluster-node-0-way[7]-via=w", "--cluster-node-0-way-7-port=9"}, {"--cluster-node-0-way-7-port=9", "--cluster-node-0-way[7]-via=w"}})
        CHECK(patched(below, flags) == "loaded node[0]/way[5]/via=v node[0]/way[7]/port=9 node[0]/way[7]/via=w");
}

// docs/cli-grammar.md: an override is dropped only where a higher layer gives what it addresses, or an instance around that.
TEST_CASE("an override below the layer that replaced what it addresses is dropped by the written ordinal", "[argv][ordinal]")
{
    CHECK(patched({{"node[0]/tag", "a"}}, {"--cluster-node-0-tag[1]=p"}, {{"node[0]/tag", "z"}}) == "loaded node[0]/tag[0]=z");
    CHECK(patched({{"node[0]/tag", "a"}, {"node[0]/tag", "b"}}, {"--cluster-node-0-tag[1]=p"}, {{"node[0]/tag[1]", "z"}}) == "loaded node[0]/tag[0]=a node[0]/tag[1]=z");
    CHECK(patched(spaced_nodes, {"--cluster-server-node-1-port=9"}, {{"server/node[4]/label", "N"}}) == "loaded node[0]/port=1 node[1]/label=N");
    CHECK(patched(spaced_nodes, {"--cluster-server-node-1-way[3]-via=9"}, {{"server/node[4]/label", "N"}}) == "loaded node[0]/port=1 node[1]/label=N");
    CHECK(patched(one_way, {"--cluster-server-node-0-way-3-via=9"}, {{"server/node[0]/label", "N"}}) == "loaded node[0]/label=N");
}

TEST_CASE("an override past the last instance is refused even where a higher layer writes that ordinal", "[argv][ordinal][strain]")
{
    CHECK(patched(spaced_nodes, {"--cluster-server-node-4-port=9"}, {{"server/node[4]/label", "N"}}).starts_with("schema_violation: argv ordinal 4 for 'cluster/server/node' is out of range: 2 instance(s) exist"));
    CHECK(patched(one_way, {"--cluster-server-node-0-way-5-via=9"}, {{"server/node[0]/way[5]/port", "3"}})
                  .starts_with("schema_violation: argv ordinal 5 for 'cluster/server/node[0]/way' is out of range: 2 instance(s) exist"));
}

TEST_CASE("a flag that names no server counts what one that names it adds", "[argv][ordinal][inheritance]")
{
    const values      below{{"server[0]/node[0]/port", "3"}, {"server[1]/node[0]/port", "4"}};
    const std::string named   = "--cluster-server[0]-node-0-way[2]-via=25";
    const std::string unnamed = "--cluster-server-node-0-way-2-via=12";
    for(const std::vector<std::string> &flags : {std::vector<std::string>{named, unnamed}, {unnamed, named}})
        CHECK(patched(below, flags) == "loaded server[0]/node[0]/port=3 server[0]/node[0]/way[2]/via=25 server[1]/node[0]/port=4");
    CHECK(loaded(node_space(), {}, runtime_layer(below), argv_layer({named}), argv_layer({unnamed})) ==
          "loaded server[0]/node[0]/port=3 server[0]/node[0]/way[2]/via=12 server[1]/node[0]/port=4");
}

TEST_CASE("comparing a unique field counts the ordinals of the flags as the load does", "[argv][ordinal][unique]")
{
    const std::string list = "${abs:cluster/node[0]/tag[2]}";
    const values      tags{{"node[0]/tag[2]", "p"}, {"node[0]/tag[4]", "q"}};
    for(const std::string flag : {"--cluster-node-0-tag[3]=t", "--cluster-node[0]-tag[3]=t"})
        check_compared_as(tags, {flag}, list, "q");
    check_compared_as(tags, {"--cluster-node-0-tag[9]=t"}, list, "t");
    const values      ways{{"server/b/node[0]/way[0]/via", "v"}};
    const std::string via = "${rel:node[0]/way[1]/via}";
    check_compared_as(ways, {adds}, via, "w");
    check_compared_as(ways, {adds, counts}, via, "x");
    check_compared_as(ways, {counts, adds}, via, "w");
    check_compared_as({{"server/b/node[2]/port", "1"}, {"server/b/node[4]/port", "2"}}, {"--cluster-server-node-1-port=9"}, "${rel:node[1]/port}", "9");
}

// docs/keyed-composition.md, "The three modes": only a container that the selected instance writes into closes up.
TEST_CASE("a container that is only inherited or lies in an element merged by key keeps its gaps with what a flag adds", "[argv][ordinal][inheritance]")
{
    CHECK(patched({{"server/a/host", "h"}, {"server/node[1]/way[2]/via", "v"}}, {"--cluster-server-node-1-way[5]-via=w"}) == "loaded host=h node[1]/way[2]/via=v node[1]/way[5]/via=w");
    CHECK(patched({{"server/a/route[0]/id", "x"}, {"server/a/route[0]/leg[2]/via", "v"}}, {"--cluster-server-route-0-leg[5]-via=w"}) ==
          "loaded route[0]/id=x route[0]/leg[2]/via=v route[0]/leg[5]/via=w");
}
