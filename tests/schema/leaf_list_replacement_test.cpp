#include "schema/leaf_list_test_support.h"

#include "nucleus/strain_scope.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/schema.h"

#include "nucleus/env/env_source.h"
#include "nucleus/env/env_emitter.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <sstream>
#include <utility>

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
    CAPTURE(scope);
    return loaded(list_space(), {.selection = "a", .scope = scope}, runtime_layer(layers)...);
}

// Each later document extends the one before it. The flat layers rank above them.
template<typename... Layers>
std::string documents(strain_scope_policy scope, const std::vector<values> &chain, const Layers &...layers)
{
    load_options options{.selection = "a", .scope = scope};
    for(std::size_t i = 0; i != chain.size(); ++i)
        options.document_paths.push_back(std::to_string(i));
    options.make_document = [&chain](const std::string &path)
    { return runtime_layer(chain[std::stoul(path)]); };
    return loaded(list_space(), options, runtime_layer(layers)...);
}

const values lower_three{{"tag", "a"}, {"tag", "b"}, {"tag", "c"}};
const values own_two{{"server/a/tag", "p"}, {"server/a/tag", "q"}};
const values node_three{{"node[0]/tag", "a"}, {"node[0]/tag", "b"}, {"node[0]/tag", "c"}};

// The environment artifact of `base` under `higher`, as a layer.
source_handle artifact_of(const values &base, const values &higher)
{
    source_stack      stack{runtime_layer(base), runtime_layer(higher)};
    const load_result original = load_config(list_space(), stack);
    REQUIRE(original);
    const auto text = env::render_document(*original);
    REQUIRE(text);
    values             given;
    std::istringstream lines(*text);
    for(std::string line; std::getline(lines, line);)
        given.emplace_back(line.substr(0, line.find('=')), line.substr(line.find('=') + 1));
    return source_handle(env_source(std::move(given)));
}

}

// docs/keyed-composition.md, "Merge modes": ordinals from 0 without a gap give the list whole, and any other set addresses single elements.
TEST_CASE("ordinals that run from zero replace the lower list whole", "[schema][leaf_list]")
{
    const values lower_two{{"tag", "a"}, {"tag", "b"}};
    CHECK(stacked(lower_three, values{{"tag[0]", "z"}}) == "loaded tag[0]=z");
    CHECK(stacked(lower_two, values{{"tag[0]", "z"}}) == "loaded tag[0]=z");
    CHECK(stacked(values{{"tag[0]", "a"}, {"tag[1]", "b"}}, values{{"tag[0]", "z"}}) == "loaded tag[0]=z");
    CHECK(stacked(values{{"tag[3]", "a"}, {"tag[7]", "b"}}, values{{"tag[0]", "z"}}) == "loaded tag[0]=z");
    CHECK(stacked(node_three, values{{"node[0]/tag[0]", "z"}}) == "loaded node[0]/tag[0]=z");
    CHECK(stacked(lower_two, values{{"tag[0]", "x"}, {"tag[0]", "y"}}) == "loaded tag[0]=y");
}

TEST_CASE("any other set of ordinals replaces or adds single elements", "[schema][leaf_list]")
{
    CHECK(stacked(values{{"tag", "a"}}, values{{"tag[2]", "z"}}) == "loaded tag[0]=a tag[1]=z");
    CHECK(stacked(values{{"tag", "a"}, {"tag", "b"}}, values{{"tag[1]", "z"}}) == "loaded tag[0]=a tag[1]=z");
    CHECK(stacked(lower_three, values{{"tag[0]", "x"}, {"tag[2]", "z"}}) == "loaded tag[0]=x tag[1]=b tag[2]=z");
}

TEST_CASE("the order in which a layer gives the elements decides nothing", "[schema][leaf_list]")
{
    CHECK(stacked(lower_three, values{{"tag[0]", "y"}, {"tag[1]", "z"}}) == "loaded tag[0]=y tag[1]=z");
    CHECK(stacked(lower_three, values{{"tag[1]", "z"}, {"tag[0]", "y"}}) == "loaded tag[0]=y tag[1]=z");
    CHECK(stacked(lower_three, values{{"tag[2]", "z"}, {"tag[0]", "x"}}) == "loaded tag[0]=x tag[1]=b tag[2]=z");
}

TEST_CASE("each layer is judged by its own ordinals", "[schema][leaf_list]")
{
    CHECK(stacked(lower_three, values{{"tag[0]", "x"}}, values{{"tag[1]", "y"}}) == "loaded tag[0]=x tag[1]=y");
    CHECK(stacked(lower_three, values{{"tag[1]", "y"}}, values{{"tag[0]", "x"}}) == "loaded tag[0]=x");
}

TEST_CASE("the environment artifact of a shortened or a gapped list replays over its base", "[schema][leaf_list][env]")
{
    const values gapped{{"tag[2]", "z"}};
    CHECK(loaded(list_space(), {}, runtime_layer(lower_three), artifact_of(lower_three, {{"tag", "z"}})) == "loaded tag[0]=z");
    CHECK(loaded(list_space(), {}, runtime_layer(gapped), artifact_of(gapped, {})) == "loaded tag[0]=z");
}

TEST_CASE("a flag with every ordinal in brackets gives a list as any other source does", "[schema][leaf_list][argv]")
{
    const config_space space = list_space();
    CHECK(loaded(space, {}, runtime_layer({{"tag", "a"}, {"tag", "b"}}), argv_layer({"--cluster-tag[0]=z"})) == "loaded tag[0]=z");
    CHECK(loaded(space, {}, runtime_layer(node_three), argv_layer({"--cluster-node[0]-tag[0]=z"})) == "loaded node[0]/tag[0]=z");
}

// Which list a flag behind a plain ordinal means is known only after the last layer, so the bracketed one must not be judged alone.
TEST_CASE("a flag with every ordinal in brackets is judged with one behind a plain ordinal", "[schema][leaf_list][argv]")
{
    CHECK(loaded(list_space(), {}, runtime_layer(node_three), argv_layer({"--cluster-node-0-tag[2]=p", "--cluster-node[0]-tag[0]=q"})) == "loaded node[0]/tag[0]=q node[0]/tag[1]=b node[0]/tag[2]=p");
}

// docs/api-using.md, the table of the scope policies: a layer that the policy keeps out replaces nothing.
TEST_CASE("the list of the selected instance is replaced by every layer that the scope admits", "[schema][leaf_list][strain]")
{
    for(const strain_scope_policy scope : policies)
    {
        CHECK(scoped(scope, own_two, values{{"server/tag[0]", "z"}}) == "loaded tag[0]=z");
        CHECK(scoped(scope, own_two, values{{"server/tag[1]", "z"}}) == "loaded tag[0]=p tag[1]=z");
        CHECK(scoped(scope, own_two, values{{"server/a/tag[0]", "z"}}) == (scope == until_next ? "loaded tag[0]=z" : "loaded tag[0]=p tag[1]=q"));
    }
}

TEST_CASE("the list of an instance replaces the inherited one, and so does inherited content of a higher document", "[schema][leaf_list][strain]")
{
    for(const strain_scope_policy scope : policies)
    {
        CHECK(documents(scope, {{{"server/tag", "p"}, {"server/tag", "q"}, {"server/a/tag[0]", "z"}}}) == "loaded tag[0]=z");
        CHECK(documents(scope, {{{"server/tag", "p"}, {"server/tag", "q"}, {"server/a/tag[1]", "z"}}}) == "loaded tag[0]=p tag[1]=z");
        CHECK(documents(scope, {{{"server/a/tag", "z"}, {"server/a/tag", "y"}}, {{"server/tag[0]", "p"}}}) == (scope == strain_scope_policy::file_level ? "loaded tag[0]=z tag[1]=y" : "loaded tag[0]=p"));
    }
}

TEST_CASE("a list outside the instance is replaced by a later document only where the scope admits it", "[schema][leaf_list][strain]")
{
    const values base{{"server/a/user", "u"}, {"node[0]/tag", "a"}, {"node[0]/tag", "b"}};
    const values whole{{"node[0]/tag[0]", "z"}};
    for(const strain_scope_policy scope : policies)
    {
        CHECK(documents(scope, {base, whole}) == (scope == strain_scope_policy::file_level ? "loaded node[0]/tag[0]=a node[0]/tag[1]=b user=u" : "loaded node[0]/tag[0]=z user=u"));
        CHECK(documents(scope, {base}, whole) == "loaded node[0]/tag[0]=z user=u");
    }
}

TEST_CASE("the list of an instance named by ordinal replaces the inherited one", "[schema][leaf_list][ordinal]")
{
    const values inherited{{"server/tag", "a"}, {"server/tag", "b"}};
    CHECK(stacked(inherited, values{{"server[0]/tag[0]", "c"}, {"server[1]/user", "h"}}) == "loaded server[0]/tag[0]=c server[1]/tag[0]=a server[1]/tag[1]=b server[1]/user=h");
    CHECK(stacked(inherited, values{{"server[0]/tag[1]", "c"}}) == "loaded server[0]/tag[0]=a server[0]/tag[1]=c");
}

// docs/api-using.md, the keying model: a value of an unselected server that does not resolve is left out of the comparison.
TEST_CASE("a unique field reads the replaced list", "[schema][leaf_list][unique]")
{
    const values servers{{"server/a/tag", "p"}, {"server/a/tag", "q"}, {"server/a/user", "q"}, {"server/b/tag", "p"}, {"server/b/tag", "q"}, {"server/b/user", "${rel:tag[1]}"}};
    const values whole{{"server/tag[0]", "z"}};
    for(const strain_scope_policy scope : policies)
    {
        CHECK(scoped(scope, servers, whole) == "loaded tag[0]=z user=q");
        CHECK(scoped(scope, servers, whole, values{{"server/tag[1]", "q"}}) == "layering_violation: unique field 'user' in container 'cluster/server' has duplicate value 'q' across instances: 'a', 'b'");
    }
}

TEST_CASE("one flat layer that gives a list through the instance and without naming it is refused at ordinals from zero too", "[schema][leaf_list][strain]")
{
    const std::string twice = " gives 'cluster/server/tag' twice: through the instance 'a' and without naming it";
    for(const std::string ordinal : {"[0]", "[1]"})
    {
        CHECK(stacked(values{{"server/a/tag[0]", "x"}, {"server/tag" + ordinal, "y"}}) == "layering_violation: source 'stack[0]'" + twice);
        CHECK(scoped(until_next, own_two, values{{"server/tag" + ordinal, "y"}, {"server/a/tag[0]", "x"}}) == "layering_violation: source 'stack[1]'" + twice);
    }
}

TEST_CASE("the list of an element merged by key belongs to its element", "[schema][leaf_list][keyed]")
{
    const values lower{{"server/route[0]/id", "x"}, {"server/route[0]/hop", "p"}, {"server/route[0]/hop", "q"}};
    for(const std::string ordinal : {"[0]", "[1]"})
    {
        const values higher{{"server/route[0]/id", "x"}, {"server/route[0]/hop" + ordinal, "z"}};
        CHECK(loaded(list_space(merge_mode::replace_by_key), {}, runtime_layer(lower), runtime_layer(higher)) == "loaded route[0]/hop[0]=z route[0]/id=x");
        CHECK(loaded(list_space(merge_mode::unite), {}, runtime_layer(lower), runtime_layer(higher)).starts_with("layering_violation: keyed collection 'cluster/server/route': identifier 'id'='x' is introduced at two layers"));
    }
    const values other{{"server/route[0]/id", "y"}, {"server/route[0]/hop[0]", "z"}};
    CHECK(loaded(list_space(merge_mode::replace_by_key), {}, runtime_layer(lower), argv_layer({"--cluster-server-route-0-hop[1]=w"}), runtime_layer(other)) ==
          "loaded route[0]/hop[0]=p route[0]/hop[1]=w route[0]/id=x route[1]/hop[0]=z route[1]/id=y");
}
