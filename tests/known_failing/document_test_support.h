#ifndef HPP_GUARD_NUCLEUS_TESTS_KNOWN_FAILING_DOCUMENT_TEST_SUPPORT_H
#define HPP_GUARD_NUCLEUS_TESTS_KNOWN_FAILING_DOCUMENT_TEST_SUPPORT_H

#include "nucleus/config_space.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/config_source/source_stack.h"

#include <string>
#include <utility>

namespace nucleus::known_failing {

inline load_result load_document(const config_space &space, std::string text, const load_options &options = {})
{
    return load_config(space, source_stack{xml_source::from(xml_source_options::of_string(std::move(text)))}, options);
}

}

#endif
