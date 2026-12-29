#include "xml/document_rendering_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/xml/xml_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>

using namespace nucleus;
using namespace nucleus::document_rendering_test;

namespace {

config_space two_roots()
{
    return sealed_space({element("beta", anchor::root()), enum_element("y", anchor::keyspace("beta"), {"on", "off"}),
                         element("alpha", anchor::root()), element("z", anchor::keyspace("alpha")), element("x", anchor::keyspace("alpha"))});
}

}

TEST_CASE("a configuration with several top-level keys is written only under a space name", "[xml][emit]")
{
    const values given{{"alpha/x", "1"}, {"beta/y", "on"}};
    check_refused(blind(given), "this one would have 2; give a space name");
    check_refused(xml::render_document(checked_config(given), two_roots()), "this one would have 2; give a space name");
    check_unreadable("<alpha><x>1</x></alpha><beta><y>on</y></beta>", "root element");

    check_reloads(blind(given, "site"), given, "site");
    check_reloads(xml::render_document(checked_config(given), two_roots(), "site"), given, "site", two_roots());
}

TEST_CASE("a configuration without a key is written only under a space name", "[xml][emit]")
{
    check_refused(blind({}), "this one would have none; give a space name");
    check_refused(xml::render_document(checked_config({}), two_roots()), "this one would have none; give a space name");
    check_unreadable("", "has no root element");
    // An element that only holds the document together would come back as a key.
    CHECK(outcome(loaded("<config />")) == "loaded config=");

    check_reloads(blind({}, "site"), {}, "site");
    check_reloads(xml::render_document(checked_config({}), two_roots(), "site"), {}, "site", two_roots());
}

TEST_CASE("a value that has fields beneath it is not written", "[xml][emit]")
{
    for(const std::string text : {"1", ""})
    {
        CAPTURE(text);
        check_refused(blind({{"a", text}, {"a/b", "2"}}), "key 'a/b': it stands beneath 'a', which has a value");
        check_refused(blind({{"r/a[0]", text}, {"r/a[0]/b", "2"}}), "key 'r/a[0]/b': it stands beneath 'r/a[0]', which has a value");
    }
    check_unreadable("<a>1<b>2</b></a>", "mixes character data with child elements");
    // An element with a child has no value, so the empty one would be lost without an error.
    CHECK(outcome(loaded("<a><b>2</b></a>")) == "loaded a/b=2");
}

TEST_CASE("a name that continues another one is an element of its own", "[xml][emit]")
{
    check_refused(blind({{"a-b", "1"}, {"a/b", "2"}, {"a", "3"}}, "site"), "it stands beneath 'a', which has a value");
    check_reloads(blind({{"a-b", "1"}, {"a/b", "2"}}, "site"), {{"a-b", "1"}, {"a/b", "2"}}, "site");
    check_reloads(blind({{"r/a-b/c", "1"}, {"r/a/b", "2"}, {"r/a/c", "3"}}), {{"r/a-b/c", "1"}, {"r/a/b", "2"}, {"r/a/c", "3"}});
}

TEST_CASE("a name with an ordinal beside the same name without one is not written", "[xml][emit]")
{
    const std::string reason = "'cluster/node' stands beside itself with and without an ordinal";
    check_refused(blind({{"cluster/node/host", "a"}, {"cluster/node[0]/port", "1"}}), reason);
    check_refused(blind({{"cluster/node/host", "a"}, {"cluster/node[0]/port", "1"}, {"cluster/node/user", "b"}}), reason);
    check_refused(blind({{"cluster/node/host", "a"}, {"cluster/node[1]/port", "1"}}), reason);
    check_refused(blind({{"cluster/node", "a"}, {"cluster/node[0]/port", "1"}}), reason);
    check_unreadable("<cluster><node><host>a</host></node><node><port>1</port></node></cluster>", "cluster/node");
}

TEST_CASE("a gap in front of an instance is named with the instance", "[xml][emit]")
{
    check_refused(blind({{"r/node[0]/port", "1"}, {"r/node[2]/port", "1"}}), "xml emit: key 'r/node[2]': repeated container has an ordinal gap before instance 2");
    check_refused(blind({{"r/tag[1]", "1"}}), "xml emit: key 'r/tag[1]': repeated container has an ordinal gap before instance 1");
}

TEST_CASE("a template has one root element or a space name", "[xml][emit][template]")
{
    check_refused(xml::render_template(two_roots()), "this one would have 2; give a space name");
    check_refused(xml::render_template(sealed_space({})), "this one would have none; give a space name");

    CHECK(outcome(loaded(xml::render_template(two_roots(), "site").value_or("refused"), "site")).starts_with("loaded alpha/x= alpha/z="));
    CHECK(outcome(loaded(xml::render_template(sealed_space({}), "site").value_or("refused"), "site")) == "loaded");
}

TEST_CASE("a template lists its elements in the order of their paths", "[xml][emit][template]")
{
    const std::string text  = xml::render_template(two_roots(), "site").value_or("refused");
    std::size_t       place = 0;
    for(const std::string part : {"<alpha>", "<x", "<z", "<beta>", "<y allowed=\"on|off\""})
    {
        CAPTURE(part, text);
        place = text.find(part, place);
        REQUIRE(place != std::string::npos);
    }
}
