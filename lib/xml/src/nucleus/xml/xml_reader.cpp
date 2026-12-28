#include "xml_reader.h"
#include "doctype.h"
#include "references.h"
#include "formatting.h"
#include "markup_fault.h"
#include "document_text.h"
#include "reader_faults.h"
#include "text_position.h"
#include "declared_encoding.h"

#include "nucleus/error.h"
#include "nucleus/format.h"

#include "nucleus/utility/display_controls.h"

#include <cstdint>
#include <utility>
#include <optional>

namespace nucleus::xml {

namespace {

// Without parse_fragment the parser drops text beside the root element and reports success, and without parse_ws_pcdata white
// space inside a value. With parse_escapes it leaves a wrong reference as text, or turns it into broken text, without an error.
constexpr std::uint32_t parse_options = (pugi::parse_default & ~pugi::parse_escapes) | pugi::parse_fragment | pugi::parse_doctype | pugi::parse_ws_pcdata;

constexpr std::string_view cdata_start = "<![CDATA[";

pugi::xml_node next_in_document(pugi::xml_node node)
{
    if(const pugi::xml_node child = node.first_child())
        return child;
    while(node && !node.next_sibling())
        node = node.parent();
    return node.next_sibling();
}

}

expected<void, config_source_error> document_arena::load(std::string bytes)
{
    m_text = std::move(bytes);
    // The parser reads UTF-16 and UTF-32 in whole units, and a short string may hold its bytes at an odd address inside the object.
    m_text.reserve(sizeof(std::string));
    pugi::xml_parse_result parsed = parse(pugi::encoding_auto);
    const auto             found  = document_layout(m_text, parsed.encoding);
    if(!found)
        return unexpected(malformed(found.error().offset, found.error().reason));
    const std::optional<unit_layout> &layout = *found;
    if(layout)
        m_text = converted_to_utf8(m_text, *layout);
    // The parser stops at a NUL character behind the root element and reports success, so its status proves nothing before this.
    if(const auto fault = character_fault(m_text))
        return unexpected(malformed(fault->offset, fault->reason));
    if(layout || parsed.encoding != pugi::encoding_utf8)
        parsed = parse(pugi::encoding_utf8);
    if(!parsed)
        return unexpected(malformed(static_cast<std::size_t>(parsed.offset), parsed.description()));
    // With parse_ws_pcdata the parser takes a '<' at the very end for the end of the white space before it.
    if(m_text.ends_with('<'))
        return unexpected(malformed(m_text.size() - 1, "Could not determine tag type"));
    return check_document();
}

// White space is formatting only as long as the references are not decoded, and beside the root it is no character data.
expected<void, config_source_error> document_arena::check_document()
{
    if(const auto fault = markup_fault(m_text, m_document))
        return unexpected(malformed(fault->offset, fault->reason));
    for(pugi::xml_node node = m_document.root(); node; node = next_in_document(node))
        drop_formatting(node);
    if(auto top_level = check_top_level(); !top_level)
        return top_level;
    return decode_values();
}

std::string document_arena::place(std::size_t offset) const
{
    return shown_position(position_at(m_text, offset));
}

// The parser reports an element at its name, which directly follows the '<'.
std::size_t document_arena::offset_of(const pugi::xml_node &element)
{
    return static_cast<std::size_t>(element.offset_debug()) - 1;
}

// Both names lie in the one buffer the document was parsed from.
std::size_t document_arena::offset_of(const pugi::xml_node &element, const pugi::xml_attribute &attribute)
{
    return static_cast<std::size_t>(element.offset_debug() + (attribute.name() - element.name()));
}

pugi::xml_parse_result document_arena::parse(pugi::xml_encoding encoding)
{
    return m_document.load_buffer(m_text.data(), m_text.size(), parse_options, encoding);
}

// XML 1.0, document: https://www.w3.org/TR/xml/#NT-document. The parser keeps no comments, processing instructions or
// declaration, and the white space is dropped by now, so every node here is a DOCTYPE, an element or character data.
expected<void, config_source_error> document_arena::check_top_level() const
{
    const pugi::xml_node first = root();
    if(!first)
        return unexpected(config_source_error{errc::malformed_source, "xml source: document has no root element"});
    for(const pugi::xml_node &node : m_document.children())
    {
        if(node == first)
            continue;
        if(node.type() == pugi::node_doctype)
        {
            if(auto doctype = check_doctype(node); !doctype)
                return doctype;
            continue;
        }
        if(node.type() == pugi::node_element)
            return unexpected(second_root(first.name(), place(offset_of(first)), node.name(), place(offset_of(node))));
        return unexpected(malformed(offset_of_text(node), nucleus::format("character data outside the root element '{}' is not permitted", detail::displayed_text(first.name()))));
    }
    return {};
}

expected<void, config_source_error> document_arena::check_doctype(const pugi::xml_node &doctype) const
{
    const std::optional<text_fault> fault = doctype_fault(doctype.value());
    if(!fault)
        return {};
    return unexpected(malformed(static_cast<std::size_t>(doctype.offset_debug()) + fault->offset, fault->reason));
}

std::size_t document_arena::offset_of_text(const pugi::xml_node &node) const
{
    const auto offset = static_cast<std::size_t>(node.offset_debug());
    if(node.type() == pugi::node_cdata)
        return offset - cdata_start.size();
    return m_text.find_first_not_of(white_space, offset);
}

// The depth of the document is not capped yet, so recursion could exhaust the stack.
expected<void, config_source_error> document_arena::decode_values()
{
    for(pugi::xml_node node = m_document.first_child(); node; node = next_in_document(node))
    {
        if(auto attributes = decode_attributes(node); !attributes)
            return attributes;
        if(node.type() != pugi::node_pcdata)
            continue;
        if(auto text = decode_value(node, static_cast<std::size_t>(node.offset_debug())); !text)
            return text;
    }
    return {};
}

expected<void, config_source_error> document_arena::decode_attributes(const pugi::xml_node &element)
{
    for(const pugi::xml_attribute &attribute : element.attributes())
    {
        const auto offset = offset_of(element, attribute) + static_cast<std::size_t>(attribute.value() - attribute.name());
        // XML 1.0, AttValue: https://www.w3.org/TR/xml/#NT-AttValue
        if(std::string_view(attribute.value()).find('<') != std::string_view::npos)
            return unexpected(malformed(m_text.find('<', offset), "'<' is not allowed in the value of an attribute; write it as '&lt;', or close the quotation mark before it"));
        if(auto value = decode_value(attribute, offset); !value)
            return value;
    }
    return {};
}

template<typename Holder>
expected<void, config_source_error> document_arena::decode_value(Holder holder, std::size_t value_offset)
{
    const std::string_view value = holder.value();
    if(value.find('&') == std::string_view::npos)
        return {};
    const auto decoded = decoded_references(value);
    if(!decoded)
        return unexpected(reference_error(value_offset, value, decoded.error()));
    if(!holder.set_value(decoded->c_str()))
        return unexpected(config_source_error{errc::malformed_source, "xml source: the document does not fit into memory"});
    return {};
}

config_source_error document_arena::reference_error(std::size_t value_offset, std::string_view value, const text_fault &fault) const
{
    return malformed(offset_in_source(m_text, value_offset, value, fault.offset), fault.reason);
}

config_source_error document_arena::malformed(std::size_t offset, std::string_view reason) const
{
    return {errc::malformed_source, nucleus::format("xml source: failed to parse input: {}, at {}", reason, place(offset))};
}

}
