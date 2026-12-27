#include "nucleus/error.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/schema/projection.h"

#include "nucleus/config_source/config_source.h"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace nucleus;

namespace {

xml_source source_of(const std::string &text)
{
    return xml_source::from(xml_source_options::of_string(text));
}

}

// A load refuses `extend` on a repeated instance for itself, so only the source shows that the two names do not clash.
TEST_CASE("extend on a repeated instance leaves its name to a child", "[xml][sibling]")
{
    schema_projection projection;
    projection.set_repeated_container("cluster/node");
    xml_source source = source_of("<cluster><node extend=\"narrow\"><extend>a</extend></node></cluster>");
    source.apply_projection(projection);
    const config_source_result pulled = source.pull();
    REQUIRE(pulled);
    REQUIRE(pulled->entries.size() == 1);
    CHECK(pulled->entries[0].path == "cluster/node[0]/extend");
}

TEST_CASE("an attribute of a named root clashes with a child of its name", "[xml][sibling]")
{
    xml_source source = source_of("<site host=\"a\"><host>b</host></site>");
    source.with_space_name("site");
    const config_source_result pulled = source.pull();
    REQUIRE_FALSE(pulled);
    CHECK(pulled.error().code == errc::malformed_source);
    CHECK(pulled.error().message == "'host' is given twice, at line 1, column 7 and line 1, column 16");
}

TEST_CASE("a source pulled without a projection refuses repeated siblings until the projection declares them", "[xml][sibling]")
{
    xml_source                 source = source_of("<cluster><tag>a</tag><tag>b</tag></cluster>");
    const config_source_result bare   = source.pull();
    REQUIRE_FALSE(bare);
    CHECK(bare.error().message == "'cluster/tag' is given twice, at line 1, column 10 and line 1, column 22");

    schema_projection projection;
    projection.set_repeated("cluster/tag");
    source.apply_projection(projection);
    const config_source_result pulled = source.pull();
    REQUIRE(pulled);
    REQUIRE(pulled->entries.size() == 2);
    CHECK(pulled->entries[0].path == "cluster/tag");
    CHECK(pulled->entries[1].path == "cluster/tag");
}
