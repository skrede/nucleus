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

const load_options select_a{.selection = "a", .scope = plain_ordinal_test::until_next};

const std::string own_first  = "--cluster-server-a-node[0]-tag[0]=";
const std::string bare_first = "--cluster-server-node[0]-tag[0]=";
const std::string first      = "--cluster-server-node-0-tag[0]=";
const std::string second     = "--cluster-server-node-0-tag[1]=";
const std::string elsewhere  = "--cluster-server-node-1-tag[1]=w";

// One layer gives the list of `node[0]` through `a` and without naming it, and `node[1]` has a list of its own.
const values both{{"server/a/node[0]/tag[0]", "x"}, {"server/node[0]/tag[1]", "y"}, {"server/a/node[1]/tag", "k"}};

std::string twice(const std::string &leaf, const std::string &source = "stack[0]")
{
    return "layering_violation: source '" + source + "' gives 'cluster/server/" + leaf + "' twice: through the instance 'a' and without naming it";
}

std::string over_both(const std::vector<std::string> &flags, const load_options &options = select_a) { return patched(both, flags, {}, options); }

std::string of_routes(merge_mode mode, const values &below, const std::vector<std::string> &flags, const values &above = {})
{
    return loaded(leaf_list_test::list_space(mode), {}, runtime_layer(below), argv_layer(flags), runtime_layer(above));
}

// Flags that a host returns as documents, the base first.
std::string of_documents(const std::vector<std::vector<std::string>> &documents)
{
    load_options options = select_a;
    for(std::size_t i = 0; i != documents.size(); ++i)
        options.document_paths.push_back(std::to_string(i));
    options.make_document = [&documents](const std::string &path)
    { return argv_layer(documents[std::stoul(path)]); };
    return loaded(node_space(), options);
}

}

// docs/api-using.md, the keying model: the refusal falls away when a higher layer replaces the list.
TEST_CASE("a list given in both forms loads once a flag gives it whole", "[argv][ordinal][leaf_list][strain]")
{
    const std::string alone = " node[1]/tag[0]=k";
    for(const std::string &flag : {first, bare_first, own_first})
    {
        CHECK(over_both({flag + "z"}) == "loaded node[0]/tag[0]=z" + alone);
        CHECK(over_both({flag + "z", elsewhere}) == "loaded node[0]/tag[0]=z" + alone + " node[1]/tag[1]=w");
        CHECK(over_both({elsewhere, flag + "z"}) == "loaded node[0]/tag[0]=z" + alone + " node[1]/tag[1]=w");
    }
    CHECK(over_both({"--cluster-server-node[0]-tag[1]=v", first + "z"}) == "loaded node[0]/tag[0]=z node[0]/tag[1]=v" + alone);
    CHECK(patched({{"server/a/node[0]/tag", "x"}, {"server/node[0]/tag", "y"}}, {first + "z"}) == "loaded node[0]/tag[0]=z");
}

TEST_CASE("a list given in both forms is refused when no higher layer gives it whole", "[argv][ordinal][leaf_list][strain]")
{
    const std::string refused = twice("node[0]/tag");
    for(const std::string &flag : {std::string("--cluster-server-node[0]-tag[1]=z"), second + "z", elsewhere})
    {
        CHECK(over_both({flag}) == refused);
        CHECK(over_both({flag, "--cluster-server-node-1-tag[0]=w"}) == refused);
    }
    CHECK(loaded(node_space(), select_a, runtime_layer({{"server/a/node[0]/port", "1"}}), argv_layer({first + "z"}), runtime_layer(both), argv_layer({elsewhere})) == twice("node[0]/tag", "stack[2]"));
    CHECK(over_both({"--cluster-server-a-node[0]-tag[2]=p", "--cluster-server-node[0]-tag[3]=q", "--cluster-server-node-0-tag[0]=z", "--cluster-server-node-0-tag[1]=z"}) == twice("node[0]/tag", "stack[1]"));
}

TEST_CASE("a flag that the load drops excuses no list given in both forms", "[argv][ordinal][leaf_list][strain]")
{
    for(const strain_scope_policy scope : plain_ordinal_test::policies)
    {
        const std::string result = over_both({own_first + "z", elsewhere}, {.selection = "a", .scope = scope});
        CHECK(result == (scope == plain_ordinal_test::until_next ? "loaded node[0]/tag[0]=z node[1]/tag[0]=k node[1]/tag[1]=w" : twice("node[0]/tag")));
    }
    CHECK(over_both({"--cluster-server-node-7-tag[0]=z"}) == twice("node[0]/tag"));
    CHECK(loaded(node_space(), select_a, runtime_layer({{"server/a/node[0]/port", "1"}}), argv_layer({first + "z"}), runtime_layer({{"server/node[0]/label", "n"}}), runtime_layer(both), argv_layer({elsewhere})) ==
          twice("node[0]/tag", "stack[3]"));
}

TEST_CASE("a load with several faults reports first a list given in both forms that no flag excuses", "[argv][ordinal][leaf_list][strain]")
{
    const auto with = [](const std::string &own, const std::string &bare)
    {
        values content = both;
        content.insert(content.end(), {{"server/a/" + own, "1"}, {"server/" + bare, "2"}});
        return content;
    };
    CHECK(patched(with("node[0]/port", "node[0]/port"), {first + "z"}, {}, select_a) == twice("node[0]/port"));
    CHECK(patched(with("node[1]/port", "node[1]/port"), {second + "z"}, {}, select_a) == twice("node[0]/tag"));
    CHECK(patched(with("node[2]/tag[0]", "node[2]/tag[1]"), {second + "z", "--cluster-server-node-2-tag[0]=z"}, {}, select_a) == twice("node[0]/tag"));
    CHECK(patched(with("node[2]/tag[0]", "node[2]/tag[1]"), {first + "z", "--cluster-server-node-2-tag[1]=z"}, {}, select_a) == twice("node[2]/tag"));
    CHECK(over_both({first + "z", "--cluster-server-node-7-port=1"}).find("argv ordinal 7") != std::string::npos);
}

TEST_CASE("the list of an element merged by key loads once a flag gives it whole", "[argv][ordinal][leaf_list][keyed]")
{
    const values routes{{"server/a/route[3]/id", "x"}, {"server/a/route[3]/hop[0]", "p"}, {"server/route[3]/hop[1]", "q"}};
    for(const merge_mode mode : {merge_mode::unite, merge_mode::replace_by_key})
    {
        CHECK(of_routes(mode, routes, {}) == twice("route[3]/hop"));
        CHECK(of_routes(mode, routes, {"--cluster-server-route-0-hop[1]=z"}) == twice("route[3]/hop"));
        CHECK(of_routes(mode, routes, {"--cluster-server-route-0-hop[0]=z"}) == "loaded route[0]/hop[0]=z route[0]/id=x");
    }
    values two_faults = routes;
    two_faults.insert(two_faults.end(), {{"server/a/route[4]/id", "y"}, {"server/route[4]/id", "z"}});
    CHECK(of_routes(merge_mode::unite, two_faults, {}) == twice("route[3]/hop"));
    CHECK(of_routes(merge_mode::replace_by_key, routes, {}, {{"server/route[0]/id", "y"}, {"server/route[0]/hop", "z"}}) == twice("route[3]/hop"));
    CHECK(of_routes(merge_mode::replace_by_key, routes, {}, {{"server/route[0]/id", "x"}, {"server/route[0]/hop", "z"}}) == "loaded route[0]/hop[0]=z route[0]/id=x");
}

// docs/api-using.md, the keying model: comparing reads an instance as it would load, and leaves out one that does not.
TEST_CASE("comparing a unique field judges a list given in both forms as the load would", "[argv][ordinal][leaf_list][unique]")
{
    const auto compared = [](const std::vector<std::string> &flags)
    {
        const values below{{"server/a/user", "1"}, {"server/a/node[1]/tag", "k"}, {"server/b/node[0]/tag[0]", "1"}, {"server/node[0]/tag[1]", "y"}, {"server/b/node[1]/tag", "k"}, {"server/b/user", "${rel:node[0]/tag[0]}"}};
        return patched(below, flags, {}, select_a);
    };
    const std::string refused = "layering_violation: unique field 'user' in container 'cluster/server' has duplicate value '1' across instances: 'a', 'b'";
    CHECK(compared({first + "1"}) == refused);
    CHECK(compared({bare_first + "1", elsewhere}) == refused);
    CHECK(compared({first + "2"}).ends_with(" user=1"));
    CHECK(compared({second + "2"}).ends_with(" user=1"));
}

// docs/keyed-composition.md, "Flat sources": what a document gives without naming the instance is inherited, and a list that the
// instance gives whole replaces the inherited one.
TEST_CASE("a document of flags gives the list of an instance and the inherited one apart", "[argv][ordinal][leaf_list][inheritance]")
{
    const std::string              port   = "--cluster-server-a-node[1]-port=3";
    const std::vector<std::string> base   = {bare_first + "a", "--cluster-server-node[0]-tag[1]=b", "--cluster-server-node[0]-tag[2]=c", "--cluster-server-node[0]-tag[3]=d"};
    const std::vector<std::string> above  = {port, own_first + "x", "--cluster-server-node[0]-tag[1]=y"};
    const std::vector<std::string> mixed  = {port, own_first + "x", "--cluster-server-node[0]-tag[1]=y", "--cluster-server-a-node[0]-tag[2]=z"};
    const auto                     beside = [&base](std::vector<std::string> flags, const std::string &flag)
    { flags.push_back(flag); return of_documents({base, flags}); };
    const std::string whole = "loaded node[0]/tag[0]=x node[1]/port=3";
    const std::string apart = "loaded node[0]/tag[0]=x node[0]/tag[1]=y node[0]/tag[2]=z node[0]/tag[3]=d node[1]/port=3";
    CHECK(of_documents({base, above}) == whole);
    CHECK(beside(above, elsewhere) == whole + " node[1]/tag[0]=w");
    CHECK(of_documents({base, mixed}) == apart);
    CHECK(beside(mixed, elsewhere) == apart + " node[1]/tag[0]=w");
    CHECK(of_documents({base, {port, first + "p", "--cluster-server-node[0]-tag[1]=q"}}) == "loaded node[0]/tag[0]=p node[0]/tag[1]=q node[1]/port=3");
    CHECK(of_documents({base, {port, first + "p", "--cluster-server-node-0-tag[2]=q", "--cluster-server-a-node[0]-tag[1]=o"}}) ==
          "loaded node[0]/tag[0]=p node[0]/tag[1]=o node[0]/tag[2]=q node[0]/tag[3]=d node[1]/port=3");
}

TEST_CASE("comparing a unique field keeps the two lists of a document of flags apart", "[argv][ordinal][leaf_list][inheritance][unique]")
{
    const auto compared = [](const std::string &own)
    {
        return of_documents({{"--cluster-server-a-user=1", "--cluster-server-a-node[1]-port=3", "--cluster-server-b-user=${rel:node[0]/tag[1]}", own, bare_first + "x", "--cluster-server-node[0]-tag[1]=1", elsewhere}});
    };
    CHECK(compared("--cluster-server-b-node[0]-tag[0]=y").ends_with(" user=1"));
    CHECK(compared("--cluster-server-b-node[0]-tag[2]=y").find("duplicate value '1'") != std::string::npos);
}
