#include "fuzz/xml_case.h"
#include "fuzz/xml_scan.h"
#include "fuzz/reference_scan.h"
#include "fuzz/xml_document_oracle.h"

#include "nucleus/capability.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/value.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

using nucleus::keyspace_entry;
using nucleus::fuzz::case_of;
using nucleus::fuzz::conservation_violation;
using nucleus::fuzz::is_ascii;
using nucleus::fuzz::loaded;
using nucleus::fuzz::outcome;
using nucleus::fuzz::refusal_violation;
using nucleus::fuzz::starts_reference;
using nucleus::fuzz::well_formedness_violation;
using nucleus::fuzz::xml_document_violation;
using nucleus::fuzz::xml_scan;
using nucleus::fuzz::xml_scanner;

using namespace std::string_view_literals;

namespace {

xml_scan scanned(std::string_view document)
{
    const std::optional<xml_scan> seen = xml_scanner(document).scan();
    REQUIRE(seen);
    CHECK_FALSE(seen->broken);
    return *seen;
}

std::vector<keyspace_entry> entries_at(const std::vector<std::string> &paths)
{
    std::vector<keyspace_entry> entries;
    for(const std::string &path : paths)
        entries.push_back(nucleus::make_entry(path, nucleus::value::owned("v"), nucleus::capability_descriptor{}));
    return entries;
}

struct document_pair
{
    std::uint8_t     options;
    std::string_view accepted;
    std::string_view refused;
};

}

TEST_CASE("the scanner counts attributes and bare elements", "[fuzz]")
{
    for(const std::string_view document : {R"(<a b="1"><c/><d>x</d></a>)", R"(<a b='>"'><c/><d>x</d></a>)", R"(<a b = "/>" ><c /><d>x</d ></a >)",
                                           R"(<a b="1"><!-- <e f="2"/> & --><c/><d>x</d></a>)", R"(<a b="1"><c/><d><![CDATA[<e/> & x]]></d></a>)",
                                           R"(<?xml version="1.0"?><a b="1"><?p <e/> & ?><c/><d>x</d></a>)", R"(<a inherit="none" b="1"><c/><d/></a>)"})
    {
        CAPTURE(document);
        const xml_scan seen = scanned(document);
        CHECK(seen.values == 3);
        CHECK(seen.roots == 1);
        CHECK(seen.outside == 0);
        CHECK(seen.bad_references == 0);
        CHECK_FALSE(seen.bare_root);
    }
}

TEST_CASE("the scanner tells a bare root and an `inherit` that is no value", "[fuzz]")
{
    CHECK(scanned("<a/>").bare_root);
    CHECK(scanned("<a>x</a>").values == 1);
    CHECK(scanned(R"(<a inherit="none"/>)").values == 0);
    CHECK_FALSE(scanned(R"(<a inherit="none"/>)").bare_root);
    CHECK(scanned(R"(<a><b inherit="none"/></a>)").values == 1);
}

TEST_CASE("a reference names a predefined entity or a character that XML allows", "[fuzz]")
{
    for(const std::string_view text : {"&#13;", "&#xA;", "&amp;", "&lt;", "&gt;", "&quot;", "&apos;", "&#x10FFFF;", "&#0000000000065;"})
    {
        CAPTURE(text);
        CHECK(starts_reference(text));
        CHECK(scanned("<a>" + std::string(text) + "</a>").bad_references == 0);
    }
    for(const std::string_view text : {"& b", "&foo ", "&", "&;", "&#;", "&#x;", "&foo;", "&#0;", "&#1;", "&#xD800;", "&#xFFFE;", "&#x110000;", "&#99999999999;", "&#+65;", "&#X41;"})
    {
        CAPTURE(text);
        CHECK_FALSE(starts_reference(text));
        CHECK(scanned("<a>" + std::string(text) + "</a>").bad_references == 1);
        CHECK(scanned("<a b='" + std::string(text) + "'/>").bad_references == 1);
    }
}

TEST_CASE("the scanner finds character data outside the root", "[fuzz]")
{
    for(const std::string_view document : {"<a/>x", "<a/>&#32;", "<a/><![CDATA[]]>", "x<a/>"})
    {
        CAPTURE(document);
        CHECK(scanned(document).outside == 1);
    }
    CHECK(scanned(" <a/>\t\r\n<!-- x --><?p x?>").outside == 0);
}

TEST_CASE("the scanner reads no DOCTYPE and reports broken markup", "[fuzz]")
{
    CHECK_FALSE(xml_scanner("<!DOCTYPE a><a/>").scan());
    for(const std::string_view document : {"<a>", "</a>", "<a></b>", "<a b/>", "<a b=1/>", "<a b=\"1/>", "<a / >", "<!-- x", "<a><![CDATA[x</a>"})
    {
        CAPTURE(document);
        CHECK(xml_scanner(document).scan().value_or(xml_scan{}).broken);
    }
}

TEST_CASE("each oracle reports a fault of its kind", "[fuzz]")
{
    for(const std::string_view document : {"<a/>x"sv, "<a/><b/>"sv, ""sv, "<a>&x</a>"sv, "<a>\x01</a>"sv, "<a/>\0"sv, "<a></b>"sv})
    {
        CAPTURE(document);
        CHECK(well_formedness_violation(document));
    }
    CHECK(refusal_violation(""));
    CHECK(refusal_violation("source 'x': "));
    CHECK(conservation_violation("<a><b/><b/></a>", entries_at({"a/b"}), false));
    CHECK(conservation_violation("<a><b/><b/></a>", entries_at({"a/b", "a/b"}), false));
    CHECK(conservation_violation("<site zone='z'/>", entries_at({}), true));
    CHECK(conservation_violation("<a><b/><c/></a>", entries_at({"a/b", "a/c"}), false) == std::nullopt);
    CHECK(conservation_violation("<site/>", entries_at({}), true) == std::nullopt);
}

TEST_CASE("a NUL among the first two bytes marks a wider encoding", "[fuzz]")
{
    CHECK(is_ascii("<a/>\0"sv));
    CHECK_FALSE(is_ascii("<\0a\0"sv));
    CHECK_FALSE(is_ascii("\0<"sv));
    CHECK_FALSE(is_ascii("h\xc3\xb6st"));
    CHECK_FALSE(is_ascii(""));
}

TEST_CASE("the oracle passes an accepted and a refused document in every case", "[fuzz]")
{
    constexpr std::string_view port    = "<cluster><server name='a' port='1'/></cluster>";
    constexpr std::string_view twice   = "<cluster><host>a</host><host>b</host></cluster>";
    constexpr std::string_view in_site = "<site><cluster><server name='a' port='1'/></cluster></site>";
    for(const document_pair &documents : {document_pair{'0', port, twice}, document_pair{'1', "<a b='1'/>", twice}, document_pair{'2', in_site, port},
                                          document_pair{'3', "<site b='1'/>", port}, document_pair{'4', port, twice}, document_pair{'5', "<a b='1'/>", twice},
                                          document_pair{'6', in_site, port}, document_pair{'7', "<site b='1'/>", port}})
    {
        CAPTURE(documents.options);
        CHECK(loaded(documents.accepted, case_of(documents.options)));
        CHECK_FALSE(loaded(documents.refused, case_of(documents.options)));
        CHECK(xml_document_violation(documents.accepted, documents.options) == std::nullopt);
        CHECK(xml_document_violation(documents.refused, documents.options) == std::nullopt);
    }
}

TEST_CASE("the oracle passes a configuration without a key", "[fuzz]")
{
    CHECK(outcome(loaded("<cluster/>", case_of('0'))) == "loaded:");
    CHECK(xml_document_violation("<cluster/>", '0') == std::nullopt);
    CHECK(outcome(loaded("<site/>", case_of('2'))) == "loaded:");
    CHECK(xml_document_violation("<site/>", '2') == std::nullopt);
}
