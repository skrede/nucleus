#ifndef HPP_GUARD_NUCLEUS_XML_XML_READER_H
#define HPP_GUARD_NUCLEUS_XML_XML_READER_H

#include "nucleus/expected.h"

#include "nucleus/config_source/config_source.h"

#include <pugixml.hpp>

#include <string>
#include <cstddef>
#include <string_view>

namespace nucleus::xml {

expected<std::string, config_source_error> read_document_file(const std::string &path);

// Owns a parsed document and the UTF-8 text it was parsed from. The text is kept for positions only: every string a view
// points to lives in the document, so this object must outlive every such view.
class document_arena
{
public:
    expected<void, config_source_error> load(std::string bytes);

    pugi::xml_node root() const { return m_document.document_element(); }

    std::string place(std::size_t offset) const;

    static std::size_t offset_of(const pugi::xml_node &element);

    static std::size_t offset_of(const pugi::xml_node &element, const pugi::xml_attribute &attribute);

private:
    std::string        m_text;
    pugi::xml_document m_document;

    pugi::xml_parse_result parse(pugi::xml_encoding encoding);

    expected<void, config_source_error> check_top_level() const;

    config_source_error second_root(const pugi::xml_node &first, const pugi::xml_node &second) const;

    std::size_t offset_of_text(const pugi::xml_node &node) const;

    config_source_error malformed(std::size_t offset, std::string_view reason) const;
};

}

#endif
