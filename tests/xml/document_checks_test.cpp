#include "xml/persist_artifact.h"
#include "xml/persist_test_support.h"
#include "xml/document_checks_support.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/keyspace/entry.h"

#include "nucleus/config_source/config_source.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <filesystem>

#ifndef _WIN32
    #include <sys/stat.h>
#endif

using namespace nucleus;
using namespace nucleus::xml_persist_test;
using namespace nucleus::document_checks_test;
using namespace std::string_literals;

namespace {

const std::string no_root = "xml source: document has no root element";

std::string outside_root(const std::string &place)
{
    return "xml source: failed to parse input: character data outside the root element 'server' is not permitted, at " + place;
}

std::string pulled(xml_source &source)
{
    const config_source_result batch = source.pull();
    if(!batch)
        return to_string(batch.error());
    std::string text;
    for(const keyspace_entry &entry : batch->entries)
        text += entry.path + "=" + std::string(entry.value.text()) + ";";
    return text;
}

void check_unreadable(const std::string &path)
{
    xml_source                 source = xml_source::from(xml_source_options::of_file(path));
    const config_source_result batch  = source.pull();
    REQUIRE_FALSE(batch);
    CAPTURE(batch.error().message);
    CHECK(batch.error().code == errc::unreadable_source);
    CHECK(batch.error().message.starts_with("xml source: cannot read file '"));
}

}

// XML 1.0 Fifth Edition, document and Misc: https://www.w3.org/TR/xml/#NT-document
TEST_CASE("text beside the root element is refused at its first character", "[xml]")
{
    check_refused("text" + server_text, outside_root("line 1, column 1"));
    check_refused("\n text" + server_text, outside_root("line 2, column 2"));
    check_refused(server_text + "text", outside_root("line 1, column 32"));
    check_refused(server_text + "\n  text", outside_root("line 2, column 3"));
    check_refused(server_text + "<!-- c -->text", outside_root("line 1, column 42"));
    check_refused("text" + server_text + "<server/>", outside_root("line 1, column 1"));
}

TEST_CASE("a character reference beside the root element is refused", "[xml]")
{
    check_refused(server_text + "&#32;", outside_root("line 1, column 32"));
    check_refused("&#32;" + server_text, outside_root("line 1, column 1"));
}

TEST_CASE("a CDATA section beside the root element is refused where it starts", "[xml]")
{
    check_refused(server_text + "<![CDATA[ ]]>", outside_root("line 1, column 32"));
    check_refused(server_text + "<![CDATA[]]>", outside_root("line 1, column 32"));
    check_refused(server_text + "\r\n<![CDATA[x]]>", outside_root("line 2, column 1"));
    check_refused("<![CDATA[x]]>" + server_text, outside_root("line 1, column 1"));
}

TEST_CASE("a document without a root element is refused", "[xml]")
{
    for(const std::string &text : {""s, " \r\n\t"s, "text"s, "<!-- c -->"s, "<?xml version=\"1.0\"?>"s, "<![CDATA[x]]>"s})
        check_refused(text, no_root);
}

TEST_CASE("a second root element is refused naming both places", "[xml]")
{
    check_refused("<a/>\n<b/>", "xml source: document has more than one root element ('a' at line 1, column 1 and 'b' at line 2, column 1)");
    check_refused(server_text + server_text, "xml source: document has more than one root element ('server' at line 1, column 1 and 'server' at line 1, column 32)");
}

TEST_CASE("the name of a root element is escaped in a refusal", "[xml]")
{
    check_refused("<a\xE2\x80\xAE/>text", "character data outside the root element 'a\\xe2\\x80\\xae' is not permitted, at line 1, column 6");
}

TEST_CASE("comments, processing instructions, a declaration, a DOCTYPE and white space load beside the root element", "[xml]")
{
    const std::string misc = "<!-- one\ntwo -->\r\n<?target one\r\ntwo?>\n\t ";
    check_loaded(server_text);
    check_loaded(misc + server_text + misc);
    check_loaded("<?xml version=\"1.0\"?>\r\n" + server_text + "\r\n");
    check_loaded("<?xml version=\"1.0\"?>\n" + misc + "<!DOCTYPE server [<!ENTITY n \"b\"><!-- ]> -->]>\n" + misc + server_text + misc);
    check_loaded("\xEF\xBB\xBF<?xml version=\"1.0\" encoding=\"UTF-8\"?>" + server_text);
}

TEST_CASE("documents in latin1, UTF-16 and UTF-32 load", "[xml]")
{
    const std::u16string utf16 = u"\uFEFF<server><host>a</host></server>";
    const std::u32string utf32 = U"\uFEFF<server><host>a</host></server>";
    check_loaded(declared("ISO-8859-1", server_text));
    for(const bool big_endian : {false, true})
    {
        check_loaded(encoded(utf16, big_endian));
        check_loaded(encoded(utf32, big_endian));
    }
}

TEST_CASE("the text of a character reference loads as text in a CDATA section and in a comment", "[xml]")
{
    check_loaded(server_with("<![CDATA[a&#0;]]>"), "a&#0;");
    check_loaded("<!-- &#0; -->" + server_with("<!-- &#0; -->a"));
}

TEST_CASE("a syntax error names its line and column", "[xml]")
{
    for(const std::string &text : {"<server><host>a</hos></server>"s, "<server>\n<host>a</hos></server>"s})
    {
        xml_source        source  = xml_source::from(xml_source_options::of_string(text));
        const std::string message = pulled(source);
        const std::string line    = text.find('\n') == std::string::npos ? "line 1, column " : "line 2, column ";
        CAPTURE(text, message);
        CHECK(message.starts_with("malformed_source: xml source: failed to parse input: "));
        CHECK(message.find(", at " + line) != std::string::npos);
        CHECK(message.find("offset") == std::string::npos);
    }
}

TEST_CASE("a source pulled twice gives the same answer twice", "[xml]")
{
    xml_source refused = xml_source::from(xml_source_options::of_string(server_text + "text"));
    REQUIRE(pulled(refused) == "malformed_source: " + outside_root("line 1, column 32"));
    REQUIRE(pulled(refused) == "malformed_source: " + outside_root("line 1, column 32"));
    xml_source loading = xml_source::from(xml_source_options::of_string(server_text));
    REQUIRE(pulled(loading) == "server/host=a;");
    REQUIRE(pulled(loading) == "server/host=a;");
}

TEST_CASE("a refused file is read again by the next pull", "[xml]")
{
    expected<temporary_artifact, std::string> file = temporary_artifact::claim("server.xml");
    REQUIRE(file);
    xml_source source = xml_source::from(xml_source_options::of_file(file->file().string()));
    write_text(*file, server_text + "text");
    REQUIRE(pulled(source) == "malformed_source: " + outside_root("line 1, column 32"));
    write_text(*file, server_text);
    REQUIRE(pulled(source) == "server/host=a;");
    check_step(file->clean_up());
}

TEST_CASE("a long document loads to its end", "[xml]")
{
    const std::string host(20000, 'a');
    check_loaded(server_with(host) + "<!-- end -->", host);
    check_refused(server_with(host) + "text", outside_root("line 1, column 20031"));
}

TEST_CASE("what is no regular file is refused as unreadable", "[xml]")
{
    expected<temporary_artifact, std::string> file = temporary_artifact::claim("server.xml");
    REQUIRE(file);
    check_unreadable(file->file().string());
    check_unreadable(file->file().parent_path().string());
#ifndef _WIN32
    REQUIRE(::mkfifo(file->file().c_str(), 0600) == 0);
    check_unreadable(file->file().string());
#endif
}

TEST_CASE("the path of an unreadable file is escaped in the refusal", "[xml]")
{
    xml_source source = xml_source::from(xml_source_options::of_file("no/such/\x1B[31m.xml"));
    REQUIRE(pulled(source).starts_with("unreadable_source: xml source: cannot read file 'no/such/\\x1b[31m.xml': "));
}
