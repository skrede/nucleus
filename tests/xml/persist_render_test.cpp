#include "xml/persist_artifact.h"
#include "xml/persist_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/xml/xml_emitter.h"

#include "nucleus/config_source/source_stack.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>
#include <string_view>

namespace test = nucleus::xml_persist_test;

TEST_CASE("emit_document writes a multi-root config only under a space name",
          "[persist][emit]")
{
    const nucleus::config config = test::checked_config(
            {{"alpha/x", "1"}, {"beta/y", "2"}});
    const auto refused = nucleus::xml::render_document_schema_blind(config);
    REQUIRE_FALSE(refused);
    CHECK(refused.error().code == nucleus::errc::malformed_source);
    CHECK(refused.error().message.find("give a space name") != std::string::npos);

    const auto rendered = nucleus::xml::render_document_schema_blind(config, "site");
    REQUIRE(rendered);
    auto source = test::xml_of(rendered.value());
    source.with_space_name("site");
    const auto reloaded = nucleus::load_config(
            nucleus::config_space{}, nucleus::source_stack{std::move(source)});
    REQUIRE(reloaded);
    REQUIRE(reloaded->keys() == config.keys());
    REQUIRE(reloaded->get("alpha/x") == "1");
    REQUIRE(reloaded->get("beta/y") == "2");
}

TEST_CASE("emit_document + load round-trip preserves a bare single-root leaf",
          "[persist][emit][fidelity]")
{
    const nucleus::config_space space    = test::port_space();
    const nucleus::config       config   = test::checked_config({{"port", "8080"}});
    const auto                  rendered = nucleus::xml::render_document(config, space);
    REQUIRE(rendered);

    const auto reloaded = nucleus::load_config(
            space, nucleus::source_stack{},
            test::document_options(rendered.value()));
    REQUIRE(reloaded);
    REQUIRE(reloaded->get("port") == "8080");
}

TEST_CASE("emit_document writes an empty config only under a space name",
          "[persist][emit]")
{
    const nucleus::config         config;
    nucleus::config_space_builder builder;
    REQUIRE(builder.register_element(
            nucleus::element("config", nucleus::anchor::root())));
    const nucleus::config_space space   = nucleus::builder_result_test::built(builder);
    const auto                  refused = nucleus::xml::render_document(config, space);
    REQUIRE_FALSE(refused);
    CHECK(refused.error().code == nucleus::errc::malformed_source);
    CHECK(refused.error().message.find("give a space name") != std::string::npos);

    const auto rendered = nucleus::xml::render_document(config, space, "site");
    REQUIRE(rendered);
    auto source = test::xml_of(rendered.value());
    source.with_space_name("site");
    const auto reloaded = nucleus::load_config(
            space, nucleus::source_stack{std::move(source)});
    REQUIRE(reloaded);
    CHECK(reloaded->empty());
}

TEST_CASE("a whitespace-only value round-trips on the named-space path",
          "[persist][emit][fidelity]")
{
    const nucleus::config config   = test::checked_config({{"motd", " "}});
    const auto            rendered = nucleus::xml::render_document_schema_blind(
            config, std::string_view("server"));
    REQUIRE(rendered);

    auto source = test::xml_of(rendered.value());
    source.with_space_name("server");
    const auto result = source.pull();
    REQUIRE(result);

    bool found = false;
    for(const auto &entry : result->entries)
        if(entry.path == "motd")
        {
            CHECK(std::string(entry.value.text()) == " ");
            found = true;
        }
    CHECK(found);
}

TEST_CASE("emit_document to a file persists a config that re-reads identically",
          "[persist]")
{
    const nucleus::config_space space = test::server_space();
    const auto                  first = nucleus::load_config(
            space, nucleus::source_stack{},
            test::document_options(test::server_document));
    REQUIRE(first);

    auto artifact = test::temporary_artifact::claim("persisted.xml");
    REQUIRE(artifact);
    test::check_step(artifact->open_out());
    const auto delivered =
            nucleus::xml::emit_document(first.value(), space, artifact->out());
    INFO((delivered ? std::string() : nucleus::to_string(delivered.error())));
    REQUIRE(delivered);
    test::check_step(artifact->flush_and_close());

    const auto second = nucleus::load_config(
            space, nucleus::source_stack{},
            test::document_options(test::checked(artifact->read())));
    REQUIRE(second);
    REQUIRE(second->keys() == first->keys());
    REQUIRE(second->get_all("server/tag") == std::vector<std::string>{"alpha", "beta"});
    test::check_step(artifact->clean_up());
}
