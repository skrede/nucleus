#include "xml/keyed_root_support.h"

#include "known_failing/load_test_support.h"
#include "known_failing/document_test_support.h"

#include "known_failing/xml/entry_points.h"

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
using namespace nucleus::keyed_root_test;

namespace {

const std::string refused = "malformed_source: source 'stack[0]': ";

std::vector<std::string> outcomes_with_reason(const config_space &space, const std::string &text)
{
    return {outcome_with_reason(load_document(space, text)), outcome_with_reason(load_file(space, text))};
}

void check_same(const std::vector<std::string> &root, const std::vector<std::string> &inside, const std::string &expected)
{
    CHECK(root == std::vector<std::string>(2, expected));
    CHECK(inside == std::vector<std::string>(2, expected));
}

void check_stack(const std::vector<std::string> &servers, const std::string &expected, const load_options &options = {})
{
    CAPTURE(servers);
    check_same(stacked(as_root(), servers, options), stacked(in_cluster(), servers, options), expected);
}

// One value of a flat source below or above the document, at `path` beneath the container of the server.
std::vector<std::string> beside_flat(const form &shape, bool below, const std::string &path, const std::string &value)
{
    const std::string          above_server = shape.close.empty() ? "" : "cluster/";
    const temporary_artifact   file         = written(document_of(shape, " name=\"a\"><port>1</port></server>"));
    std::vector<source_handle> documents    = sources_of(file);
    std::vector<std::string>   outcomes;
    for(source_handle &document : documents)
    {
        source_stack  stack;
        source_handle flat(runtime_source({{above_server + path, value}}));
        stack.push_back(below ? std::move(flat) : std::move(document));
        stack.push_back(below ? std::move(document) : std::move(flat));
        outcomes.push_back(without_cluster(outcome_with_reason(load_config(shape.space, stack))));
    }
    return outcomes;
}

void check_beside_flat(bool below, const std::string &path, const std::string &value, const std::string &expected)
{
    CAPTURE(below, path, value);
    check_same(beside_flat(as_root(), below, path, value), beside_flat(in_cluster(), below, path, value), expected);
}

void check_chain(const std::string &derived, const std::string &base, const std::string &expected)
{
    CAPTURE(derived, base);
    check_same(chained(as_root(), derived, base), chained(in_cluster(), derived, base), expected);
}

void check_root(const config_space &space, const std::string &text, const std::string &expected)
{
    CAPTURE(text);
    CHECK(outcomes_with_reason(space, text) == std::vector<std::string>(2, expected));
}

}

TEST_CASE("a root that gives its key is that instance, alone and in a stack", "[xml][keyed_root]")
{
    const std::string first  = " name=\"a\"><port>1</port></server>";
    const std::string second = " name=\"a\"><port>2</port></server>";
    const std::string one    = "loaded server/name=a server/port=1";
    const std::string two    = "loaded server/name=a server/port=2";
    check_stack({first}, one);
    check_stack({first}, one, {.selection = "a"});
    check_stack({"><name>a</name><port>1</port></server>"}, one, {.selection = "a"});
    check_stack({first, second}, one);
    check_stack({first, " name=\"a\" host=\"h\"/>"}, one);
    check_stack({first, second}, two, {.scope = strain_scope_policy::container_open_until_next_strain});
    check_stack({first, "><port>2</port></server>"}, two);
}

TEST_CASE("a flat source that names the instance of a root is another layer of that instance", "[xml][keyed_root]")
{
    check_beside_flat(true, "server/a/host", "h", "loaded server/host=h server/name=a");
    check_beside_flat(true, "server/a/port", "0", "loaded server/name=a server/port=0");
    check_beside_flat(false, "server/a/host", "h", "loaded server/name=a server/port=1");
    check_beside_flat(false, "server/a/port", "2", "loaded server/name=a server/port=1");
    check_beside_flat(false, "server/b/host", "h", "invalid_selection: container 'server' holds 2 primary-keyed instances ('a', 'b') and no instance is selected: a config space resolves exactly one");
    check_beside_flat(false, "server/name", "b", "layering_violation: identity field 'server/name' is read-only; source at rank 1 cannot override it");
    check_beside_flat(true, "server/name", "b", "layering_violation: identity field 'server/name' is read-only; source at rank 0 cannot override it");
    check_beside_flat(true, "server/host", "h", "loaded server/host=h server/name=a server/port=1");
    check_beside_flat(false, "server/port", "2", "loaded server/name=a server/port=2");
}

TEST_CASE("documents for two instances are told apart by the selection", "[xml][keyed_root]")
{
    const std::vector<std::string> servers{" name=\"a\" host=\"h\"/>", " name=\"b\" port=\"2\"/>"};
    check_stack(servers, "invalid_selection: container 'server' holds 2 primary-keyed instances ('a', 'b') and no instance is selected: a config space resolves exactly one");
    check_stack(servers, "loaded server/host=h server/name=a", {.selection = "a"});
    check_stack(servers, "loaded server/name=b server/port=2", {.selection = "b"});
}

TEST_CASE("a derived root states how it extends the instance of its base", "[xml][keyed_root]")
{
    const std::string base = " name=\"a\"><port>1</port></server>";
    check_chain(" name=\"a\" extend=\"wide\"><port>2</port></server>", base, "loaded server/name=a server/port=2");
    check_chain(" name=\"a\" extend=\"narrow\"><port>2</port></server>", base, "loaded server/name=a server/port=1");
    check_chain("><port>2</port></server>", base, "loaded server/name=a server/port=2");
    check_chain(" name=\"a\"><port>2</port></server>", base,
                "layering_violation: primary-key value 'a' in container 'server' is introduced at multiple layers without an extend disposition: "
                "re-opening a named instance in a derived file requires an explicit extend attribute");
}

TEST_CASE("the grammar attributes of a keyed root leave their names to a child", "[xml][keyed_root]")
{
    check_root(as_root().space, "<server inherit=\"none\" name=\"a\" extend=\"wide\"><inherit>x</inherit><extend>y</extend></server>",
               "loaded server/extend=y server/inherit=x server/name=a");
    check_root(as_root().space, "<server name=\"a\" extend=\"both\"/>",
               refused + "unknown extend value 'both' on element 'server'; expected \"narrow\" or \"wide\", at line 1, column 18");
}

TEST_CASE("the attribute inherit of a root is grammar where the key field has that name", "[xml][keyed_root]")
{
    const config_space space = as_root("inherit").space;
    check_root(space, "<server inherit=\"none\"><port>1</port></server>", "loaded server/port=1");
    check_root(space, "<server inherit=\"none\"><inherit>a</inherit><port>1</port></server>", "loaded server/inherit=a server/port=1");
    CHECK(outcomes(space, "<server inherit=\"none\"><inherit>a</inherit></server>", {.selection = "a"}) == std::vector<std::string>(2, "loaded server/inherit=a"));
}

TEST_CASE("a root whose key names no instance or is given twice is refused", "[xml][keyed_root]")
{
    const std::string fault = "schema_violation: source 'stack[0]': primary-key value ";
    check_stack({" name=\"\"/>"}, fault + "'' in container 'server' is empty: an empty value names no instance; give it a value or leave the entry out");
    check_stack({" name=\"a/b\"/>"}, fault + "'a/b' in container 'server' holds the path separator '/'");
    check_stack({" name=\"port\"/>"}, fault + "'port' in container 'server' collides with a declared element of the same name: a strain cannot be keyed by a sibling element's name");
    check_root(as_root().space, "<server name=\"a\"><name>b</name></server>", refused + "'server/a/name' is given twice, at line 1, column 9 and line 1, column 18");
}

TEST_CASE("every other root is read as before, and takes no extend", "[xml][keyed_root]")
{
    const std::string  extend   = "extend attribute is not permitted on element 'server'; it is only valid on a primary-keyed container instance, at line 1, column 9";
    const config_space plain    = sealed_space({element("server", anchor::root()), element("port", anchor::keyspace("server"))});
    const config_space repeated = sealed_space({repeated_element("server", anchor::root()), element("port", anchor::keyspace("server"))});
    check_root(as_root().space, "<server><port>1</port></server>", "loaded server/port=1");
    check_root(plain, "<server><port>1</port></server>", "loaded server/port=1");
    check_root(repeated, "<server><port>1</port></server>", refused + "key path 'server/port' addresses repeated container 'server' without naming an instance");
    for(const config_space &space : {as_root().space, plain, repeated})
        check_root(space, "<server extend=\"wide\"><port>1</port></server>", refused + extend);
    check_root(sealed_space({element("server", anchor::root())}), "<server>s</server>", "loaded server=s");
    check_root(sealed_space({element("server", anchor::root())}), "<server extend=\"wide\"/>", refused + extend);
}
