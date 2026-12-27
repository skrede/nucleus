#include "xml_reader.h"
#include "document_text.h"
#include "text_position.h"

#include "nucleus/error.h"
#include "nucleus/format.h"

#include "nucleus/utility/display_controls.h"

#include <array>
#include <cstdint>
#include <fstream>
#include <istream>
#include <utility>
#include <optional>
#include <filesystem>
#include <system_error>

namespace nucleus::xml {

namespace {

// Without parse_fragment the parser drops text beside the root element and reports success.
constexpr std::uint32_t parse_options = pugi::parse_default | pugi::parse_fragment;

constexpr std::string_view cdata_start = "<![CDATA[";

config_source_error unreadable(const std::string &path, std::string_view reason)
{
    return {errc::unreadable_source, nucleus::format("xml source: cannot read file '{}': {}", detail::displayed_text(path), reason)};
}

// Opening a FIFO would wait for a writer, so the kind of the file is judged first.
expected<void, config_source_error> check_regular_file(const std::string &path)
{
    std::error_code                    code;
    const std::filesystem::file_status status = std::filesystem::status(path, code);
    if(status.type() == std::filesystem::file_type::not_found)
        return unexpected(unreadable(path, "the file was not found"));
    if(status.type() == std::filesystem::file_type::none)
        return unexpected(unreadable(path, code.message()));
    if(!std::filesystem::is_regular_file(status))
        return unexpected(unreadable(path, "it is not a regular file"));
    return {};
}

std::string read_to_end(std::istream &in)
{
    std::string            bytes;
    std::array<char, 8192> chunk{};
    while(in)
    {
        in.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
        bytes.append(chunk.data(), static_cast<std::size_t>(in.gcount()));
    }
    return bytes;
}

std::optional<unit_layout> layout_of(pugi::xml_encoding encoding)
{
    if(encoding == pugi::encoding_latin1)
        return unit_layout{1, false};
    if(encoding == pugi::encoding_utf16_le || encoding == pugi::encoding_utf16_be)
        return unit_layout{2, encoding == pugi::encoding_utf16_be};
    if(encoding == pugi::encoding_utf32_le || encoding == pugi::encoding_utf32_be)
        return unit_layout{4, encoding == pugi::encoding_utf32_be};
    return std::nullopt;
}

}

expected<std::string, config_source_error> read_document_file(const std::string &path)
{
    if(auto regular = check_regular_file(path); !regular)
        return unexpected(regular.error());
    std::ifstream in(path, std::ios::binary);
    if(!in)
        return unexpected(unreadable(path, "the file cannot be opened"));
    std::string bytes = read_to_end(in);
    // Not every standard library reports a read error on the stream; a text shorter than its file shows it too.
    std::error_code      code;
    const std::uintmax_t size = std::filesystem::file_size(path, code);
    if(in.bad() || code || bytes.size() < size)
        return unexpected(unreadable(path, "the file could not be read to its end"));
    return bytes;
}

expected<void, config_source_error> document_arena::load(std::string bytes)
{
    m_text                                  = std::move(bytes);
    pugi::xml_parse_result           parsed = parse(pugi::encoding_auto);
    const std::optional<unit_layout> layout = layout_of(parsed.encoding);
    if(layout)
        m_text = converted_to_utf8(m_text, *layout);
    // The parser stops at a NUL character behind the root element and reports success, so its status proves nothing before this.
    if(const auto fault = character_fault(m_text))
        return unexpected(malformed(fault->offset, fault->reason));
    if(layout)
        parsed = parse(pugi::encoding_utf8);
    if(!parsed)
        return unexpected(malformed(static_cast<std::size_t>(parsed.offset), parsed.description()));
    return check_top_level();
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

// XML 1.0, document: https://www.w3.org/TR/xml/#NT-document. The parser keeps no comments, processing instructions,
// declaration, DOCTYPE or white space, so every node here is an element or character data.
expected<void, config_source_error> document_arena::check_top_level() const
{
    const pugi::xml_node first = root();
    if(!first)
        return unexpected(config_source_error{errc::malformed_source, "xml source: document has no root element"});
    for(const pugi::xml_node &node : m_document.children())
    {
        if(node == first)
            continue;
        if(node.type() == pugi::node_element)
            return unexpected(second_root(first, node));
        return unexpected(malformed(offset_of_text(node), nucleus::format("character data outside the root element '{}' is not permitted", detail::displayed_text(first.name()))));
    }
    return {};
}

config_source_error document_arena::second_root(const pugi::xml_node &first, const pugi::xml_node &second) const
{
    return {errc::malformed_source,
            nucleus::format("xml source: document has more than one root element ('{}' at {} and '{}' at {})",
                            detail::displayed_text(first.name()), place(offset_of(first)),
                            detail::displayed_text(second.name()), place(offset_of(second)))};
}

std::size_t document_arena::offset_of_text(const pugi::xml_node &node) const
{
    const auto offset = static_cast<std::size_t>(node.offset_debug());
    if(node.type() == pugi::node_cdata)
        return offset - cdata_start.size();
    return m_text.find_first_not_of(" \t\r\n", offset);
}

config_source_error document_arena::malformed(std::size_t offset, std::string_view reason) const
{
    return {errc::malformed_source, nucleus::format("xml source: failed to parse input: {}, at {}", reason, place(offset))};
}

}
