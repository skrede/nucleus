#include "xml/document_checks_support.h"

#include "known_failing/load_test_support.h"

#include "xml/persist_artifact.h"
#include "xml/persist_test_support.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/utility/escaped_text.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <string_view>

using namespace nucleus;
using namespace nucleus::known_failing;
using document_checks_test::check_refusal;
using xml_persist_test::checked;
using xml_persist_test::temporary_artifact;

namespace {

// One document, read under the space name `engine` and without one, where the root is the first segment.
struct row
{
    std::string text;
    std::string named;
    std::string unnamed;
};

config_space port_beside(const schema_element &sibling, const anchor &at)
{
    std::vector<schema_element> elements{sibling, element("port", at)};
    if(!at.is_root())
        elements.insert(elements.begin(), element("engine", anchor::root()));
    return sealed_space(elements);
}

config_space fields_beneath(const anchor &at)
{
    return port_beside(element("host", at), at);
}

config_space keyed_beneath(const anchor &at)
{
    return port_beside(primary_key_element("name", at), at);
}

const anchor in_engine = anchor::keyspace("engine");

temporary_artifact written(const std::string &text)
{
    expected<temporary_artifact, std::string> file = temporary_artifact::claim("engine.xml");
    REQUIRE(file);
    xml_persist_test::write_text(*file, text);
    return std::move(file).value();
}

source_handle source_of(xml_source_options options, std::string_view space_name)
{
    xml_source source = xml_source::from(std::move(options));
    source.with_space_name(space_name);
    return source_handle(std::move(source));
}

// The load of the string entry point, then of the file entry point.
std::vector<load_result> loads(const config_space &space, const std::string &text, std::string_view space_name)
{
    temporary_artifact       file = written(text);
    std::vector<load_result> results;
    results.push_back(load_config(space, source_stack{source_of(xml_source_options::of_string(text), space_name)}));
    results.push_back(load_config(space, source_stack{source_of(xml_source_options::of_file(file.file().string()), space_name)}));
    xml_persist_test::check_step(file.clean_up());
    return results;
}

std::vector<std::string> reasons(const config_space &space, const std::string &text, std::string_view space_name)
{
    std::vector<std::string> texts;
    for(const load_result &result : loads(space, text, space_name))
        texts.push_back(escaped_text(outcome_with_reason(result)));
    return texts;
}

void check_loaded(const row &expected, const config_space &named, const config_space &unnamed)
{
    CAPTURE(expected.text);
    CHECK(reasons(named, expected.text, "engine") == std::vector<std::string>(2, expected.named));
    CHECK(reasons(unnamed, expected.text, "") == std::vector<std::string>(2, expected.unnamed));
}

void check_malformed(const row &expected)
{
    CAPTURE(expected.text);
    for(const load_result &result : loads(fields_beneath(anchor::root()), expected.text, "engine"))
        check_refusal(result, expected.named);
    for(const load_result &result : loads(fields_beneath(in_engine), expected.text, ""))
        check_refusal(result, expected.unnamed);
}

void check_violation(const config_space &space, const std::string &text, std::string_view space_name, const std::string &reason)
{
    for(const load_result &result : loads(space, text, space_name))
    {
        CAPTURE(text, escaped_text(outcome_with_reason(result)));
        REQUIRE_FALSE(result);
        CHECK(result.error().code == errc::schema_violation);
        CHECK(result.error().message.find(reason) != std::string::npos);
    }
}

}

TEST_CASE("an attribute on the root is a field, with and without a space name", "[xml][root_attribute]")
{
    const std::vector<row> rows{
            {"<engine host=\"h\"><port>1</port></engine>", "loaded host=h port=1", "loaded engine/host=h engine/port=1"},
            {"<engine><host>h</host><port>1</port></engine>", "loaded host=h port=1", "loaded engine/host=h engine/port=1"},
            {"<engine host=\"h\"/>", "loaded host=h", "loaded engine/host=h"},
            {"<engine/>", "loaded", "loaded"},
            {"<engine inherit=\"none\"/>", "loaded", "loaded"},
            {"<engine inherit=\"none\" host=\"h\"/>", "loaded host=h", "loaded engine/host=h"}};
    for(const row &expected : rows)
        check_loaded(expected, fields_beneath(anchor::root()), fields_beneath(in_engine));
}

TEST_CASE("an undeclared attribute on the root is refused by the schema, a namespace declaration included", "[xml][root_attribute]")
{
    for(const std::string name : {"zzz", "xmlns", "xmlns:xsi", "xsi:schemaLocation"})
    {
        const std::string text = "<engine " + name + "=\"u\"><port>1</port></engine>";
        check_violation(fields_beneath(anchor::root()), text, "engine", "path '" + name + "' is not declared by the schema");
        check_violation(fields_beneath(in_engine), text, "", "path 'engine/" + name + "' is not declared by the schema");
    }
    check_loaded({"<engine zzz=\"u\"/>", "loaded zzz=u", "loaded engine/zzz=u"}, sealed_space({}), sealed_space({}));
}

TEST_CASE("a primary key on the root gives the same as an attribute and as a child", "[xml][root_attribute]")
{
    check_loaded({"<engine name=\"a\"><port>1</port></engine>", "loaded name=a port=1", "loaded engine/name=a engine/port=1"},
                 keyed_beneath(anchor::root()), keyed_beneath(in_engine));
    for(const std::string key : {"a", "", "a/b", "x[0]"})
    {
        CAPTURE(key);
        const std::string attribute = "<engine name=\"" + key + "\"><port>1</port></engine>";
        const std::string child     = "<engine><name>" + key + "</name><port>1</port></engine>";
        CHECK(reasons(keyed_beneath(anchor::root()), attribute, "engine") == reasons(keyed_beneath(anchor::root()), child, "engine"));
        CHECK(reasons(keyed_beneath(in_engine), attribute, "") == reasons(keyed_beneath(in_engine), child, ""));
    }
}

TEST_CASE("a root that no field can hold is refused, with and without a space name", "[xml][root_attribute]")
{
    const std::string      twice   = "' is given twice, at line 1, column 9 and line 1, column 18";
    const std::string      extend  = "extend attribute is not permitted on element 'engine'; it is only valid on a primary-keyed container instance, at line 1, column 9";
    const std::string      inherit = "(an empty value would resolve to the declaring file's own directory), at line 1, column 9";
    const std::string      mixed   = "element 'engine' mixes character data with attributes; mixed content is not a supported configuration shape, at line 1, column 1";
    const std::vector<row> rows{
            {"<engine host=\"a\"><host>b</host></engine>", "'host" + twice, "'engine/host" + twice},
            {"<engine host=\"a\" host=\"b\"/>", "'host" + twice, "'engine/host" + twice},
            {"<engine extend=\"wide\"/>", extend, extend},
            {"<engine inherit=\"\"/>", inherit, inherit},
            {"<engine host=\"h\">x</engine>", mixed, mixed}};
    for(const row &expected : rows)
        check_malformed(expected);
    for(const load_result &result : loads(fields_beneath(anchor::root()), "<engine>x</engine>", "engine"))
        check_refusal(result, "named-space root element 'engine' carries character data with no representable key, at line 1, column 1");
    check_violation(fields_beneath(in_engine), "<engine>x</engine>", "", "path 'engine' names a container, which carries no value of its own");
}

TEST_CASE("the attributes of an inherited root are fields too", "[xml][root_attribute]")
{
    const temporary_artifact child  = written("<engine inherit=\"base.xml\" host=\"h\"/>");
    const temporary_artifact parent = written("<engine host=\"g\" port=\"2\"/>");
    const auto               load   = [](const xml_source_options &derived, const xml_source_options &base)
    {
        load_options options;
        options.document_paths = {"derived.xml"};
        options.make_document  = [&](const std::string &path)
        { return source_of(path == "derived.xml" ? derived : base, "engine"); };
        return outcome_with_reason(load_config(fields_beneath(anchor::root()), source_stack{}, options));
    };
    CHECK(load(xml_source_options::of_string(checked(child.read())), xml_source_options::of_string(checked(parent.read()))) == "loaded host=h port=2");
    CHECK(load(xml_source_options::of_file(child.file().string()), xml_source_options::of_file(parent.file().string())) == "loaded host=h port=2");
}
