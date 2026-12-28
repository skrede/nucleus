#include "xml/document_checks_support.h"

#include "known_failing/load_test_support.h"

#include "known_failing/xml/entry_points.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/utility/escaped_text.h"

#include "nucleus/config_source/config_source.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>

using namespace nucleus;
using namespace nucleus::known_failing;
using document_checks_test::check_refusal;

namespace {

// U+009B starts a terminal sequence in one character, and U+202E reorders the line it is shown in: CVE-2021-42574.
const std::string name       = "h\xC2\x9B\xE2\x80\xAE";
const std::string shown_name = "h\\xc2\\x9b\\xe2\\x80\\xae";

config_space keyed_space()
{
    return sealed_space({element("cluster", anchor::root()),
                         element("server", anchor::keyspace("cluster")),
                         primary_key_element("name", anchor::keyspace("cluster/server")),
                         repeated_element("route", anchor::keyspace("cluster/server")),
                         element("port", anchor::keyspace("cluster/server/route"))});
}

void check_refused(const std::string &text, const std::string &message_end, const config_space &space = sealed_space({}))
{
    CAPTURE(escaped_text(text));
    check_refusal(load_document(space, text), message_end);
    check_refusal(load_file(space, text), message_end);
}

void check_named_root_refused(const std::string &text, const std::string &message)
{
    CAPTURE(escaped_text(text));
    xml_source source = xml_source::from(xml_source_options::of_string(text));
    source.with_space_name(name);
    const config_source_result pulled = source.pull();
    REQUIRE_FALSE(pulled);
    CHECK(pulled.error().code == errc::malformed_source);
    CHECK(pulled.error().message == message);
}

}

TEST_CASE("text that an element cannot hold is refused at its place, with the names escaped", "[xml][refusal]")
{
    const std::string unsupported = "; mixed content is not a supported configuration shape, at line 2, column 1";
    check_refused("<c>\n<" + name + ">t<a/></" + name + "></c>", "element '" + shown_name + "' mixes character data with child elements" + unsupported);
    check_refused("<c>\n<" + name + " a=\"1\">t</" + name + "></c>", "element '" + shown_name + "' mixes character data with attributes" + unsupported);
    check_refused("<cluster><server name=\"" + name + "\">\n<route>t</route></server></cluster>",
                  "element 'cluster/server/" + shown_name + "/route[0]' is a declared container but carries only character data, at line 2, column 1", keyed_space());
}

TEST_CASE("nesting beyond the cap is refused at the place of the element, with its path escaped", "[xml][refusal]")
{
    // The root has the depth 0, so the 66th element is the first one beyond the cap of 64. A start tag has five characters.
    std::string open;
    std::string close;
    std::string path = shown_name;
    for(std::size_t depth = 0; depth < 67; ++depth)
    {
        open += "<" + name + ">";
        close += "</" + name + ">";
        if(depth > 0 && depth < 66)
            path += "/" + shown_name;
    }
    check_refused(open + close, "element nesting exceeds the depth cap (64) at '" + path + "', at line 1, column 326");
}

TEST_CASE("a misplaced or wrong grammar attribute is refused at its place, with what it echoes escaped", "[xml][refusal]")
{
    check_refused("<c>\n<" + name + " inherit=\"none\"/></c>",
                  "inherit attribute is not permitted on element '" + shown_name + "'; it is only valid on the document root element, at line 2, column 6");
    check_refused("<c>\n<" + name + " extend=\"wide\"/></c>",
                  "extend attribute is not permitted on element '" + shown_name + "'; it is only valid on a primary-keyed container instance, at line 2, column 6");
    check_refused("<cluster>\n<server name=\"a\" extend=\"" + name + "\"/></cluster>",
                  "unknown extend value '" + shown_name + "' on element 'server'; expected \"narrow\" or \"wide\", at line 2, column 18", keyed_space());
    check_refused("<" + name + "\ninherit=\"\"/>", "(an empty value would resolve to the declaring file's own directory), at line 2, column 1");
}

TEST_CASE("a key given to two instances is refused at both places, with the key escaped", "[xml][refusal]")
{
    const std::string server = "<server name=\"" + name + "\"/>";
    check_refused("<cluster>" + server + "\n" + server + "</cluster>",
                  "duplicate primary-key value '" + shown_name + "' in container 'cluster/server', at line 1, column 10 and line 2, column 1", keyed_space());
}

TEST_CASE("a refused root of a named space is reported at its place, with its name escaped", "[xml][refusal]")
{
    const std::string other = "o\xE2\x80\xAE";
    check_named_root_refused("\n<" + other + "/>", "xml source: expected root element '" + shown_name + "', found 'o\\xe2\\x80\\xae', at line 2, column 1");
    check_named_root_refused("\n<" + name + ">t</" + name + ">",
                             "xml source: named-space root element '" + shown_name + "' carries character data with no representable key, at line 2, column 1");
    check_named_root_refused("<" + name + " extend=\"wide\"/>", "extend attribute is not permitted on element '" + shown_name + "'; it is only valid on a primary-keyed container instance, at line 1, column 6");
    check_named_root_refused("<" + name + " inherit=\"\"/>", "inherit attribute on element '" + shown_name + "' names no parent; an inherit attribute must name a parent document or carry the opt-out keyword 'none' "
                                                                                                             "(an empty value would resolve to the declaring file's own directory), at line 1, column 6");
}
