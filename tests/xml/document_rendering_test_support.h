#ifndef HPP_GUARD_NUCLEUS_TESTS_XML_DOCUMENT_RENDERING_TEST_SUPPORT_H
#define HPP_GUARD_NUCLEUS_TESTS_XML_DOCUMENT_RENDERING_TEST_SUPPORT_H

#include "xml/persist_test_support.h"

#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/xml/xml_source.h"
#include "nucleus/xml/xml_emitter.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <string>
#include <utility>

namespace nucleus::document_rendering_test {

using known_failing::outcome;
using known_failing::sealed_space;
using xml_persist_test::checked_config;

using rendering = expected<std::string, error>;
using values    = std::map<std::string, std::string>;

inline load_result loaded(const std::string &document, const std::string &space_name = "", const config_space &space = sealed_space({}), const load_options &options = {})
{
    xml_source source = xml_persist_test::xml_of(document);
    source.with_space_name(space_name);
    return load_config(space, source_stack{std::move(source)}, options);
}

inline rendering blind(values given, const std::string &space_name = "")
{
    return xml::render_document_schema_blind(checked_config(std::move(given)), space_name);
}

inline void check_refused(const rendering &rendered, const std::string &reason)
{
    REQUIRE_FALSE(rendered);
    CHECK(rendered.error().code == errc::malformed_source);
    CHECK(rendered.error().message.find(reason) != std::string::npos);
}

inline void check_reloads(const rendering &rendered, const values &given, const std::string &space_name = "", const config_space &space = sealed_space({}))
{
    INFO((rendered ? std::string{} : rendered.error().message));
    REQUIRE(rendered);
    CHECK(outcome(loaded(*rendered, space_name, space)) == outcome(load_result(checked_config(given))));
}

// The control of a refusal: what would have been written, spelled by hand, is no document that the reader takes.
inline void check_unreadable(const std::string &document, const std::string &reason, const std::string &space_name = "", const config_space &space = sealed_space({}))
{
    const load_result result = loaded(document, space_name, space);
    REQUIRE_FALSE(result);
    CHECK(result.error().code == errc::malformed_source);
    CHECK(result.error().message.find(reason) != std::string::npos);
}

}

#endif
