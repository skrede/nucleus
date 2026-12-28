#include "fuzz/xml_scan.h"
#include "fuzz/scanned_document.h"

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <string_view>

using nucleus::fuzz::shown;
using nucleus::fuzz::xml_scan;
using nucleus::fuzz::xml_scanner;

namespace fault = nucleus::fuzz::fault;

namespace {

using faults = std::set<std::string_view>;

xml_scan scanned(std::string_view document)
{
    return xml_scanner(document, {false, {}}).scan();
}

}

TEST_CASE("a DOCTYPE is read to its end, and what the reader refuses in it is found outside comments, instructions and literals", "[fuzz]")
{
    for(const std::string_view subset : {"", "<!ENTITY e 'a>b'><!ELEMENT a ANY>", "<!-- <!ATTLIST <![ %d; ' -->", "<?p <!ATTLIST <![ %d; ' ?>", "<!ENTITY e \"<!ATTLIST <![ %d; '\">",
                                         "<!ENTITY % d 'x'>", "<!ELEMENT a % >", "<!ENTITY e PUBLIC 'p' 's' NDATA n>", "<!NOTATION n SYSTEM \"s\">"})
    {
        CAPTURE(subset);
        const xml_scan seen = scanned("<!DOCTYPE a [" + std::string(subset) + "]><a b='1'/>");
        CHECK(seen.faults.empty());
        CHECK(shown(seen.values) == " a/b='1'");
    }
    CHECK(scanned("<!DOCTYPE a [<!ATTLIST a b CDATA 'd'>]><a/>").faults.contains(fault::attribute_list));
    CHECK(scanned("<a/><!DOCTYPE a [<!-- ' --><!ATTLIST a b CDATA 'd'>]>").faults.contains(fault::attribute_list));
    CHECK(scanned("<!DOCTYPE a [<!ENTITY % d 'x'> %d;]><a/>").faults == faults{fault::parameter_reference});
    CHECK(scanned("<!DOCTYPE a SYSTEM a.dtd%\xC3\xA9;><a/>").faults == faults{fault::parameter_reference});
    CHECK(scanned("<!DOCTYPE a [<![IGNORE['x']]>]><a/>").faults.contains(fault::conditional_section));
    CHECK(scanned("<!DOCTYPE a [<?XML?>]><a/>").faults == faults{fault::misplaced_declaration});
    for(const std::string_view subset : {"<!attlist a b CDATA>", "<! ATTLIST a b CDATA>", "<!ELEMENTS a>", "<!>"})
        CHECK(scanned("<!DOCTYPE a [" + std::string(subset) + "]><a/>").faults == faults{fault::unknown_declaration});
    for(const std::string_view subset : {"<!ENTITY n 'a''><!ATTLIST a b CDATA><!ENTITY m 'a''>", "<!ENTITY n 'a' '> %d; '>", "<!ELEMENT a '>'>", "<!ENTITY n PUBLIC '<' 's'>", "<!NOTATION n 'a'>", " 'a'", "<!ENTITY n a'b'>"})
        CHECK(scanned("<!DOCTYPE a [" + std::string(subset) + "]><a/>").faults == faults{fault::literal});
    for(const std::string_view subset : {"<!ENTITY n 'a'b>", "<!ENTITY n SYSTEM 'a' b>", "<!NOTATION n SYSTEM 'a' NDATA b>"})
        CHECK(scanned("<!DOCTYPE a [" + std::string(subset) + "]><a/>").faults == faults{fault::literal});
    for(const std::string_view subset : {"<!ELEMENT a <!-- c -->>", "<!ENTITY n <?p x?>>"})
        CHECK(scanned("<!DOCTYPE a [" + std::string(subset) + "]><a/>").faults == faults{fault::open_declaration});
    CHECK(scanned("<!DOCTYPE a<?p [?>><a/>").faults == faults{fault::open_declaration});
    for(const std::string_view subset : {"% d;", "d;", "&d;", "%;", "<!ELEMENT a ANY>x"})
        CHECK(scanned("<!DOCTYPE a [" + std::string(subset) + "]><a/>").faults == faults{fault::text_in_doctype});
    CHECK(scanned("<!DOCTYPE a 's'><a/>").faults == faults{fault::literal});
    CHECK(scanned("<!DOCTYPE a [").faults == faults{fault::markup, fault::no_root});
}

TEST_CASE("the scanner finds markup that lacks its end and reaches to the next one", "[fuzz]")
{
    for(const std::string_view document : {"<a><!-- x -><b/><!-- y --></a>", "<!-- x ---><a/>", "<!DOCTYPE a [<!-- x -- y -->]><a/>"})
        CHECK(scanned(document).faults == faults{fault::comment});
    for(const std::string_view document : {"<a><?p><b/><?q?></a>", "<?xmlversion='1.0'?><a/>", "<!DOCTYPE a [<?p><!ATTLIST a b CDATA 'd'><?q?>]><a/>", "<!DOCTYPE a [<?-- x --><?q?>]><a/>"})
        CHECK(scanned(document).faults == faults{fault::instruction});
    CHECK(scanned("<?xml version='1.0'><a/><?p?><a/>").faults == faults{fault::declaration});
    CHECK(scanned(R"(<a b="c><d/></a><a b="/>)").faults == faults{fault::attribute_value});
    for(const std::string_view document : {"<!----><!-- - --><a/>", "<?p?><?p > ?><a/>", "<a b='>&lt;'/>"})
        CHECK(scanned(document).faults.empty());
}
