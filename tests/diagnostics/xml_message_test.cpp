#include "diagnostics/message_row.h"

#include "schema/artifact_replay_support.h"

#include "known_failing/document_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/xml/xml_emitter.h"

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <string>
#include <utility>

using namespace nucleus;
using namespace nucleus::message_test;
using namespace nucleus::artifact_replay_test;

namespace {

// cluster / {mode, node[] / port}
config_space cluster_space()
{
    const anchor cluster = anchor::keyspace("cluster");
    return sealed_space({element("cluster", anchor::root()), element("mode", cluster), repeated_element("node", cluster), element("port", anchor::keyspace("cluster/node"))});
}

std::string input_refusal(const std::string &document)
{
    const load_result result = known_failing::load_document(cluster_space(), document);
    return result ? "" : result.error().message;
}

std::string text_refusal(const std::string &text)
{
    return input_refusal("<cluster><mode>" + text + "</mode></cluster>");
}

// The byte above 0x7F makes the reader ask for the encoding.
std::string declaration_refusal(const std::string &declared)
{
    return input_refusal("<?xml " + declared + "?>\n<cluster><mode>caf\xc3\xa9</mode></cluster>");
}

config holding(content held)
{
    auto made = config::from_values(std::move(held));
    REQUIRE(made);
    return std::move(made).value();
}

std::string refusal(const rendering &rendered)
{
    return rendered ? "" : rendered.error().message;
}

std::string output_refusal(content held)
{
    return refusal(xml::render_document(holding(std::move(held)), cluster_space()));
}

std::string blind_refusal(content held)
{
    return refusal(xml::render_document_schema_blind(holding(std::move(held)), "root"));
}

std::string undeclared_ordinal_refusal(const std::string &text)
{
    const load_result loaded = load_values(sealed_space({}), {{text + "/a[0]", "b"}});
    REQUIRE(loaded);
    return refusal(xml::render_document_schema_blind(*loaded));
}

}

TEST_CASE("a reference in a document that names no character is shown", "[diagnostics][xml]")
{
    check_rows({{"xml input: a character reference without a number", [](const std::string &text)
                 { return text_refusal("&#" + text + ";"); }, 0, reaching::xml_text},
                {"xml input: an entity that XML does not predefine", [](const std::string &text)
                 { return text_refusal("&" + text + ";"); }, 0, reaching::xml_name}});
}

TEST_CASE("a declaration that tells no readable encoding is shown", "[diagnostics][xml]")
{
    check_rows({{"xml input: a malformed declaration", [](const std::string &text)
                 { return declaration_refusal("version='" + text + "='"); }, 0, reaching::xml_text},
                {"xml input: an encoding that cannot be read", [](const std::string &text)
                 { return declaration_refusal("version='1.0' encoding='" + text + "'"); }, 0, reaching::xml_text}});
}

TEST_CASE("a key that the schema gives another shape is shown", "[diagnostics][xml]")
{
    check_rows({{"xml output: an ordinal on a plain element", [](const std::string &text)
                 { return output_refusal({{"cluster[0]/" + text, "a"}}); }, 0, reaching::one_line_text},
                {"xml output: a repeated element without an ordinal", [](const std::string &text)
                 { return output_refusal({{"cluster/node/" + text, "a"}}); }, 0, reaching::one_line_text},
                {"xml output: an undeclared key", [](const std::string &text)
                 { return output_refusal({{"cluster/" + text, "a"}}); }, 0, reaching::one_line_text},
                {"xml output: an ordinal in a space without a schema", undeclared_ordinal_refusal, 0, reaching::any_text}});
    CHECK(output_refusal({{"cluster/node[0]", "a"}}) == "xml emit: key 'cluster/node[0]': schema path 'cluster/node' is structural and cannot carry a scalar");
}

TEST_CASE("keys that share no document are shown", "[diagnostics][xml]")
{
    check_rows({{"xml output: a value above elements", [](const std::string &text)
                 { return blind_refusal({{text, "a"}, {text + "/a", "b"}}); }, 0, reaching::xml_name},
                {"xml output: an element with and without an ordinal", [](const std::string &text)
                 { return blind_refusal({{text + "/a", "a"}, {text + "[0]/b", "b"}}); }, 0, reaching::xml_name},
                {"xml output: a gap in the ordinals", [](const std::string &text)
                 { return blind_refusal({{text + "[1]/a", "a"}}); }, 0, reaching::xml_name}});
}

TEST_CASE("a name or a value that XML cannot hold is shown", "[diagnostics][xml]")
{
    check_rows({{"xml output: a segment that is no name", [](const std::string &text)
                 { return blind_refusal({{text + " ", "a"}}); }, 0, reaching::one_line_text},
                {"xml output: a value with the opening of a token", [](const std::string &text)
                 { return blind_refusal({{text, "${"}}); }, 0, reaching::xml_name},
                {"xml output: a space name that is no name", [](const std::string &text)
                 { return refusal(xml::render_template(cluster_space(), text + " ")); }, 0, reaching::any_text}});
}

// docs/constraint-groups.md: a report of the schema gate has its reasons on lines of their own.
TEST_CASE("the report on a key that the schema refuses keeps its line breaks in every artifact", "[diagnostics][xml][argv][env]")
{
    schema_element key       = key_of_server();
    key.allowed_values       = {"a"};
    const config_space space = server_space(key);
    for(const std::string &name : texts_for(reaching::any_text))
    {
        const load_result loaded = load_values(space, {{"cluster/server/" + name + "/port", "80"}});
        REQUIRE(loaded);
        for(const artifact form : every_artifact)
        {
            CAPTURE(form);
            CHECK(known_failing::misquoted_parts(refusal(rendered(form, *loaded, space)), 1, name) == "");
        }
    }
}
