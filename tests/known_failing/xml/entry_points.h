#ifndef HPP_GUARD_NUCLEUS_TESTS_KNOWN_FAILING_XML_ENTRY_POINTS_H
#define HPP_GUARD_NUCLEUS_TESTS_KNOWN_FAILING_XML_ENTRY_POINTS_H

#include "known_failing/load_test_support.h"
#include "known_failing/document_test_support.h"

#include "xml/persist_artifact.h"
#include "xml/persist_test_support.h"

#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/utility/escaped_text.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

namespace nucleus::known_failing {

inline load_result load_file(const config_space &space, const std::string &text, const load_options &options = {})
{
    expected<xml_persist_test::temporary_artifact, std::string> file = xml_persist_test::temporary_artifact::claim("cluster.xml");
    REQUIRE(file);
    xml_persist_test::write_text(*file, text);
    REQUIRE(xml_persist_test::checked(file->read()) == text);
    load_result result = load_config(space, source_stack{xml_source::from(xml_source_options::of_file(file->file().string()))}, options);
    xml_persist_test::check_step(file->clean_up());
    return result;
}

// The escaped outcome of the string entry point, then of the file entry point.
inline std::vector<std::string> outcomes(const config_space &space, const std::string &text, const load_options &options = {})
{
    return {escaped_text(outcome(load_document(space, text, options))), escaped_text(outcome(load_file(space, text, options)))};
}

// Every text an entry point did not refuse, with the leaves it loaded.
inline std::vector<std::string> accepted(const config_space &space, const std::vector<std::string> &texts, const load_options &options = {})
{
    std::vector<std::string> loaded;
    for(const std::string &text : texts)
    {
        if(const load_result result = load_document(space, text, options))
            loaded.push_back("string: " + escaped_text(text + " -> " + outcome(result)));
        if(const load_result result = load_file(space, text, options))
            loaded.push_back("file: " + escaped_text(text + " -> " + outcome(result)));
    }
    return loaded;
}

}

#endif
