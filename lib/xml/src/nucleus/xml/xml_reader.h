#ifndef HPP_GUARD_NUCLEUS_XML_XML_READER_H
#define HPP_GUARD_NUCLEUS_XML_XML_READER_H

#include "document_text.h"

#include "nucleus/expected.h"

#include "nucleus/config_source/config_source.h"

#include <pugixml.hpp>

#include <string>
#include <cstddef>
#include <string_view>

namespace nucleus::xml {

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

    expected<void, config_source_error> check_document();

    expected<void, config_source_error> check_top_level() const;

    expected<void, config_source_error> check_doctype(const pugi::xml_node &doctype) const;

    expected<void, config_source_error> decode_values();

    expected<void, config_source_error> decode_attributes(const pugi::xml_node &element);

    // `holder` is a text node or an attribute; its value starts at `value_offset` of the text.
    template<typename Holder>
    expected<void, config_source_error> decode_value(Holder holder, std::size_t value_offset);

    config_source_error reference_error(std::size_t value_offset, std::string_view value, const text_fault &fault) const;

    std::size_t offset_of_text(const pugi::xml_node &node) const;

    config_source_error malformed(std::size_t offset, std::string_view reason) const;
};

}

#endif
