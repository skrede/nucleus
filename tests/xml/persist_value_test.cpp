#include "xml/persist_test_support.h"

#include "nucleus/xml/xml_emitter.h"

#include "nucleus/config_source/source_stack.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

namespace test = nucleus::xml_persist_test;

namespace {

using rendering = nucleus::expected<std::string, nucleus::error>;

std::vector<std::string> values_with_a_carriage_return()
{
    return {"a\rb", "\r", " \r\n", "\r\n", "a\r\n&lt;", "a\r]]>\r&#13;"};
}

void check_reloads(const rendering &rendered, const nucleus::config_space &space, const std::string &key, const std::vector<std::string> &values)
{
    REQUIRE(rendered);
    CAPTURE(*rendered);
    const auto reloaded = nucleus::load_config(space, nucleus::source_stack{}, test::document_options(*rendered));
    REQUIRE(reloaded);
    CHECK(reloaded->get_all(key) == values);
}

}

TEST_CASE("a value with a carriage return reloads as it was", "[persist][emit][fidelity]")
{
    for(const std::string &value : values_with_a_carriage_return())
    {
        const nucleus::config config = test::checked_config({{"port", value}});
        check_reloads(nucleus::xml::render_document(config, test::port_space()), test::port_space(), "port", {value});
        check_reloads(nucleus::xml::render_document_schema_blind(config), test::port_space(), "port", {value});
    }
}

TEST_CASE("a list element with a carriage return reloads as it was", "[persist][emit][fidelity]")
{
    const nucleus::config_space space = test::repeated_tags_space();
    for(const std::string &value : values_with_a_carriage_return())
    {
        const nucleus::config config = test::checked_config({{"cluster/tags[0]", value}, {"cluster/tags[1]", "x"}, {"cluster/tags[2]", value}});
        check_reloads(nucleus::xml::render_document(config, space), space, "cluster/tags", {value, "x", value});
        check_reloads(nucleus::xml::render_document_schema_blind(config), space, "cluster/tags", {value, "x", value});
    }
}

TEST_CASE("emit_document + load round-trip preserves a whitespace-only value",
          "[persist][emit][fidelity]")
{
    const nucleus::config_space space = test::port_space();
    for(const std::string &whitespace : {
                std::string(" "), std::string("\t"), std::string("\n")})
    {
        const nucleus::config config = test::checked_config(
                {{"port", whitespace}});
        const auto rendered = nucleus::xml::render_document(config, space);
        REQUIRE(rendered);

        const auto reloaded = nucleus::load_config(
                space, nucleus::source_stack{},
                test::document_options(rendered.value()));
        REQUIRE(reloaded);
        CHECK(reloaded->get("port") == whitespace);
    }
}

TEST_CASE("emit_document + load round-trip preserves a whitespace-only repeated-leaf value",
          "[persist][emit][fidelity]")
{
    const nucleus::config_space space  = test::repeated_tags_space();
    const nucleus::config       config = test::checked_config(
            {{"cluster/tags[0]", " "}, {"cluster/tags[1]", "x"}});
    const auto rendered = nucleus::xml::render_document(config, space);
    REQUIRE(rendered);

    const auto reloaded = nucleus::load_config(
            space, nucleus::source_stack{},
            test::document_options(rendered.value()));
    REQUIRE(reloaded);
    REQUIRE(reloaded->get_all("cluster/tags") == std::vector<std::string>{" ", "x"});
}
