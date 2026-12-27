#include "nucleus/error.h"

#include "nucleus/xml/xml_source.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <clocale>

namespace {

class character_locale_guard
{
public:
    // A locale that does not exist here leaves the current one in force.
    explicit character_locale_guard(const char *name)
            : m_previous(std::setlocale(LC_CTYPE, nullptr))
    {
        std::setlocale(LC_CTYPE, name);
    }

    ~character_locale_guard() { std::setlocale(LC_CTYPE, m_previous.c_str()); }

    character_locale_guard(const character_locale_guard &)            = delete;
    character_locale_guard &operator=(const character_locale_guard &) = delete;
    character_locale_guard(character_locale_guard &&)                 = delete;
    character_locale_guard &operator=(character_locale_guard &&)      = delete;

private:
    std::string m_previous;
};

nucleus::xml_source xml_of(const std::string &text)
{
    return nucleus::xml_source::from(nucleus::xml_source_options::of_string(text));
}

}

TEST_CASE("a pathologically deep document fails with a depth-cap error, not a crash",
          "[xml][robustness]")
{
    constexpr int levels = 100;
    std::string   doc;
    for(int i = 0; i < levels; ++i)
        doc += "<a>";
    doc += "v";
    for(int i = 0; i < levels; ++i)
        doc += "</a>";

    auto src    = xml_of(doc);
    auto pulled = src.pull();
    REQUIRE_FALSE(pulled);
    REQUIRE(pulled.error().message.find("depth cap") != std::string::npos);
}

TEST_CASE("a nonexistent file reports an unreadable file, not a parse failure",
          "[xml][robustness]")
{
    auto src = nucleus::xml_source::from(
            nucleus::xml_source_options::of_file("no/such/directory/config.xml"));
    auto pulled = src.pull();
    REQUIRE_FALSE(pulled);
    REQUIRE(pulled.error().message.find("cannot read file") != std::string::npos);
    REQUIRE(pulled.error().message.find("no/such/directory/config.xml") != std::string::npos);
    REQUIRE(pulled.error().message.find("parse") == std::string::npos);
}

TEST_CASE("a file name that is not valid in the character set of the system is an unreadable file", "[xml][robustness]")
{
    const std::string before = std::setlocale(LC_CTYPE, nullptr);
    {
        // The MSVC library then converts a name from UTF-8, where the byte FF is never valid. Other libraries keep the bytes.
        const character_locale_guard guard(".UTF-8");
        auto                         source = nucleus::xml_source::from(nucleus::xml_source_options::of_file("\xff.xml"));
        const auto                   pulled = source.pull();
        REQUIRE_FALSE(pulled);
        CHECK(pulled.error().code == nucleus::errc::unreadable_source);
        CHECK(pulled.error().message.starts_with("xml source: cannot read file '\xff.xml': "));
    }
    CHECK(std::setlocale(LC_CTYPE, nullptr) == before);
}

TEST_CASE("a missing file and a directory are refused with their reasons", "[xml][robustness]")
{
    const auto refusal_of = [](const std::string &name)
    {
        const auto pulled = nucleus::xml_source::from(nucleus::xml_source_options::of_file(name)).pull();
        return pulled ? "loaded" : pulled.error().message;
    };
    CHECK(refusal_of("no/such/config.xml") == "xml source: cannot read file 'no/such/config.xml': the file was not found");
    CHECK(refusal_of(".") == "xml source: cannot read file '.': it is not a regular file");
}

TEST_CASE("garbage input reports the first character that XML does not allow", "[xml][robustness]")
{
    auto src    = xml_of("\x01\x02 this is not xml at all >>>");
    auto pulled = src.pull();
    REQUIRE_FALSE(pulled);
    REQUIRE(pulled.error().message.find("failed to parse input: the character U+0001 is not allowed in XML, at line 1, column 1") != std::string::npos);
}

TEST_CASE("an element-free document reports the missing root element",
          "[xml][robustness]")
{
    auto src    = xml_of("<!-- only a comment, no root -->");
    auto pulled = src.pull();
    REQUIRE_FALSE(pulled);
    REQUIRE(pulled.error().message.find("document has no root element") != std::string::npos);
}
