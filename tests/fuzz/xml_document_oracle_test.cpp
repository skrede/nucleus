#include "fuzz/xml_case.h"
#include "fuzz/xml_scan.h"
#include "fuzz/refusal_oracle.h"
#include "fuzz/declared_oracle.h"
#include "fuzz/scanned_document.h"
#include "fuzz/xml_document_oracle.h"

#include "nucleus/capability.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/value.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <optional>
#include <string_view>

using nucleus::keyspace_entry;
using nucleus::fuzz::case_of;
using nucleus::fuzz::conservation_violation;
using nucleus::fuzz::declared_violation;
using nucleus::fuzz::lacks_selected_key;
using nucleus::fuzz::loaded;
using nucleus::fuzz::outcome;
using nucleus::fuzz::path_rule;
using nucleus::fuzz::read_value;
using nucleus::fuzz::refusal_violation;
using nucleus::fuzz::scanned_value;
using nucleus::fuzz::well_formedness_violation;
using nucleus::fuzz::without_ordinals;
using nucleus::fuzz::xml_document_violation;
using nucleus::fuzz::xml_scan;
using nucleus::fuzz::xml_scanner;

using namespace std::string_view_literals;

namespace {

constexpr bool mark = true;

xml_scan scanned(std::string_view document, const path_rule &rule = {false, {}})
{
    return xml_scanner(document, rule).scan();
}

xml_scan scanned_cluster(std::string_view document)
{
    return scanned(document, {false, "cluster/server"});
}

std::vector<keyspace_entry> entries_of(const std::vector<scanned_value> &values)
{
    std::vector<keyspace_entry> entries;
    for(const scanned_value &value : values)
        entries.push_back(nucleus::make_entry(value.path, nucleus::value::owned(value.text), nucleus::capability_descriptor{}));
    return entries;
}

struct document_pair
{
    std::uint8_t     options;
    std::string_view accepted;
    std::string_view refused;
};

}

TEST_CASE("a refusal without a reason and an accepted document that is no XML are reported", "[fuzz]")
{
    CHECK(refusal_violation(""));
    CHECK(refusal_violation("source 'x': "));
    CHECK(refusal_violation("source 'x': a reason") == std::nullopt);
    for(const std::string_view document : {"<a/>x"sv, "<a/><b/>"sv, ""sv, "<a>&x</a>"sv, "<a>\x01</a>"sv, "<a>\xEF\xBF\xBE</a>"sv, "<a/>\0"sv, "<a></b>"sv})
    {
        CAPTURE(document);
        CHECK(well_formedness_violation(std::string(document), scanned(document)));
    }
    CHECK(well_formedness_violation("<a>x</a>", scanned("<a>x</a>")) == std::nullopt);
    CHECK(well_formedness_violation("<a/><b/>", scanned("<a/><b/>")) == "a document with a second root element was accepted");
}

TEST_CASE("without a schema each value is read once, at its path and with its text", "[fuzz]")
{
    const xml_scan seen = scanned("<a><b>x<!-- c -->y</b><c/></a>");
    CHECK(conservation_violation(seen, entries_of({{"a/c", ""}, {"a/b", "xy"}})) == std::nullopt);
    CHECK(conservation_violation(seen, entries_of({{"a/b", "xy"}})) == "the document gives a/b='xy' a/c='' and the reader a/b='xy'");
    CHECK(conservation_violation(seen, entries_of({{"a/b", "xy"}, {"a/c", ""}, {"a/d", ""}})));
    CHECK(conservation_violation(seen, entries_of({{"a/b", "x"}, {"a/c", ""}})) == "the document gives a/b='xy' a/c='' and the reader a/b='x' a/c=''");
    CHECK(conservation_violation(scanned("<a><b/><b/></a>"), entries_of({{"a/b", ""}, {"a/b", ""}})) == "'a/b' was read twice");
    CHECK(conservation_violation(scanned("<site zone='z'/>", {true, {}}), entries_of({})));
    CHECK(conservation_violation(scanned("<site/>", {true, {}}), entries_of({})) == std::nullopt);
}

TEST_CASE("under the schema a path that two instances give is reported", "[fuzz]")
{
    const xml_scan anonymous = scanned_cluster("<cluster><server><port>1</port></server><server><port>2</port></server></cluster>");
    CHECK(declared_violation(anonymous, {{{"cluster/server/port", "1"}, !mark}, {{"cluster/server/port", "2"}, !mark}}) == "'cluster/server/port' was read twice under the schema");
    const xml_scan beside_named = scanned_cluster("<cluster><server name='a'><port>1</port></server><server><a><port>2</port></a></server></cluster>");
    CHECK(declared_violation(beside_named, {{{"cluster/server/a/name", "a"}, !mark}, {{"cluster/server/a/port", "1"}, !mark}, {{"cluster/server/a/port", "2"}, !mark}}) ==
          "'cluster/server/a/port' was read twice under the schema");
}

TEST_CASE("under the schema a repeated value and the mark of an empty container may share a path", "[fuzz]")
{
    CHECK(without_ordinals("a[0]/b[12]/c") == "a/b/c");
    CHECK(without_ordinals("a[0") == "a");
    const xml_scan marks = scanned_cluster("<cluster><server><tls/></server><server><tls/></server></cluster>");
    CHECK(declared_violation(marks, {{{"cluster/server/tls", ""}, mark}, {{"cluster/server/tls", ""}, mark}}) == std::nullopt);
    const xml_scan repeated = scanned_cluster("<cluster><tag>x</tag><tag>y</tag><node port='1'/><node port='2'/></cluster>");
    CHECK(declared_violation(repeated, {{{"cluster/tag", "x"}, !mark}, {{"cluster/tag", "y"}, !mark}, {{"cluster/node[0]/port", "1"}, !mark}, {{"cluster/node[1]/port", "2"}, !mark}}) == std::nullopt);
    CHECK(declared_violation(repeated, {{{"cluster/tag", "x"}, !mark}, {{"cluster/node[0]/port", "1"}, !mark}, {{"cluster/node[1]/port", "2"}, !mark}}));
}

TEST_CASE("the oracle passes an accepted and a refused document in every case", "[fuzz]")
{
    constexpr std::string_view port       = "<cluster><server name='a' port='1'/></cluster>";
    constexpr std::string_view twice      = "<cluster><host>a</host><host>b</host></cluster>";
    constexpr std::string_view in_site    = "<site><cluster><server name='a' port='1'/></cluster></site>";
    constexpr std::string_view keyed_root = "<server port='1'><name>a</name><tag/><tag>x</tag></server>";
    for(const document_pair &documents : {document_pair{'0', port, twice}, document_pair{'1', "<a b='1'/>", twice}, document_pair{'2', in_site, port},
                                          document_pair{'3', "<site b='1'/>", port}, document_pair{'4', port, twice}, document_pair{'5', "<a b='1'/>", twice},
                                          document_pair{'6', in_site, port}, document_pair{'7', "<site b='1'/>", port},
                                          document_pair{'8', keyed_root, port}})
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

TEST_CASE("the oracle judges a document that is not ASCII and one with a DOCTYPE", "[fuzz]")
{
    for(const std::string_view document : {"<a b='\xC3\xB6'>\r\n<c>\xF0\x9F\x98\x80\ty</c></a>"sv, "<?xml version='1.0' encoding='latin1'?><a>\xF6</a>"sv, "<?xml encoding='GBK'?><a>\xF6</a>"sv, "\xEF\xBB\xBF<a/>"sv,
                                           "<a>\xF6</a>"sv, "<!DOCTYPE a [<!ENTITY e 'x'>]><a>y</a>"sv, "<!DOCTYPE a [<!ATTLIST a b CDATA 'x'>]><a/>"sv, "\0<a/>"sv, "a\0<a/>"sv, ""sv, "\xEF\xBB\xBF"sv, "\xEF\xBB\xBF\0"sv})
    {
        CAPTURE(document);
        CHECK(xml_document_violation(document, '0') == std::nullopt);
        CHECK(xml_document_violation(document, '1') == std::nullopt);
    }
}

TEST_CASE("a selected instance without a written key is the one document whose failure to load again is passed", "[fuzz]")
{
    constexpr std::string_view keyless = "<cluster><server><a><port>1</port></a></server></cluster>";
    CHECK(outcome(loaded(keyless, case_of('4'))) == "loaded: cluster/server/port='1'");
    CHECK(xml_document_violation(keyless, '4') == std::nullopt);
    const nucleus::load_result first  = loaded(keyless, case_of('4'));
    const nucleus::load_result named  = loaded("<cluster><server name='a' port='1'/></cluster>", case_of('4'));
    const nucleus::load_result lost   = loaded("<cluster><server port='1'/></cluster>", case_of('4'));
    const nucleus::load_result broken = loaded("<cluster>", case_of('4'));
    REQUIRE(first);
    REQUIRE(named);
    CHECK(lacks_selected_key(*first, lost, case_of('4')));
    CHECK_FALSE(lacks_selected_key(*first, lost, case_of('0')));
    CHECK_FALSE(lacks_selected_key(*first, lost, case_of('5')));
    CHECK_FALSE(lacks_selected_key(*first, named, case_of('4')));
    CHECK_FALSE(lacks_selected_key(*first, broken, case_of('4')));
    CHECK_FALSE(lacks_selected_key(*named, lost, case_of('4')));
}
