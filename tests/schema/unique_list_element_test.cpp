#include "schema/leaf_list_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::leaf_list_test;

namespace {

using flags = std::vector<std::string>;

source_handle layer(const values &content) { return runtime_layer(content); }

source_handle layer(const flags &tokens) { return argv_layer(tokens); }

source_handle layer(const std::string &document) { return source_handle(xml_source::from(xml_source_options::of_string(document))); }

template<typename... Layers>
std::string with_users(const std::string &selected, const values &users, const Layers &...layers)
{
    return loaded(list_space(), {.selection = selected}, layer(users), layer(layers)...);
}

// Two servers must not load one value (docs/api-using.md, "Keying model: primary key, uniqueness, strains"): `a` loads the text, so a
// server `b` that states it is refused, whichever of the two is selected.
template<typename... Layers>
void check_compared_as(const std::string &user, const std::string &text, const Layers &...layers)
{
    CAPTURE(user, text);
    CHECK(with_users("a", {{"server/a/user", user}}, layers...).ends_with(" user=" + text));
    for(const std::string selected : {"a", "b"})
        CHECK(with_users(selected, {{"server/a/user", user}, {"server/b/user", text}}, layers...) ==
              "layering_violation: unique field 'user' in container 'cluster/server' has duplicate value '" + text + "' across instances: 'a', 'b'");
}

const std::string first  = "${abs:cluster/node[1]/tag[0]}";
const std::string second = "${abs:cluster/node[1]/tag[1]}";
const values      plain{{"node[0]/tag", "x"}, {"node[1]/tag", "p"}, {"node[1]/tag", "q"}};
const values      beside_ordinals{{"node[0]/tag[0]", "x"}, {"node[1]/tag", "p"}, {"node[1]/tag", "q"}};

}

TEST_CASE("a unique field reads a later element of a plain list beside a list written with ordinals", "[schema][unique][leaf_list]")
{
    check_compared_as(second, "q", beside_ordinals);
    check_compared_as("${abs:cluster/node[1]/tag[2]}", "r", beside_ordinals, values{{"node[1]/tag", "p"}, {"node[1]/tag", "q"}, {"node[1]/tag", "r"}});
}

TEST_CASE("a unique field reads a later element of a plain list that names no server", "[schema][unique][leaf_list]")
{
    check_compared_as("${rel:tag[1]}", "q", values{{"server/c/tag[0]", "z"}}, values{{"server/tag", "p"}, {"server/tag", "q"}});
    check_compared_as("${rel:node[1]/tag[1]}", "q", values{{"server/c/node[0]/tag[0]", "z"}, {"server/node[1]/tag", "p"}, {"server/node[1]/tag", "q"}});
}

TEST_CASE("a unique field reads a later element of a plain list where a flag gives another list an ordinal", "[schema][unique][leaf_list][argv]")
{
    check_compared_as(second, "q", plain, flags{"--cluster-node-0-tag[0]=y"});
}

TEST_CASE("a unique field reads a later element of a list from a document", "[schema][unique][leaf_list][xml]")
{
    const std::string document = "<cluster><node><tag>x</tag></node><node><tag>p</tag><tag>q</tag></node></cluster>";
    check_compared_as(second, "q", values{{"node[0]/tag[0]", "x"}}, document);
}

TEST_CASE("a unique field reads a later element of a plain list that a higher source replaced", "[schema][unique][leaf_list]")
{
    check_compared_as(second, "s", beside_ordinals, values{{"node[1]/tag", "r"}, {"node[1]/tag", "s"}});
}

TEST_CASE("a unique field falls back only where the list lacks the element", "[schema][unique][leaf_list]")
{
    const std::string present = "${abs:cluster/node[1]/tag[1] ?? 'z'}";
    check_compared_as(present, "q", beside_ordinals);
    check_compared_as("${abs:cluster/node[1]/tag[2] ?? 'z'}", "z", beside_ordinals);
    const values users{{"server/a/user", present}, {"server/b/user", "z"}};
    CHECK(with_users("a", users, beside_ordinals).ends_with(" user=q"));
    CHECK(with_users("b", users, beside_ordinals).ends_with(" user=z"));
}

TEST_CASE("a unique field reads the first element, a list beside no ordinal and a closed list as the load gives them", "[schema][unique][leaf_list]")
{
    check_compared_as(first, "p", beside_ordinals);
    check_compared_as(first, "r", beside_ordinals, values{{"node[1]/tag", "r"}, {"node[1]/tag", "s"}});
    check_compared_as(second, "q", plain);
    check_compared_as(second, "q", values{{"node[0]/tag", "x"}, {"node[1]/tag[2]", "p"}, {"node[1]/tag[5]", "q"}});
}
