#include "nucleus/xml/xml_grammar.h"
#include "nucleus/xml/xml_rendering.h"
#include "nucleus/xml/document_builder.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/detail/message_format.h"

#include "nucleus/schema/schema.h"

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/ordinal_sort_key.h"

#include "nucleus/utility/display_controls.h"

#include <map>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <algorithm>
#include <string_view>

namespace nucleus::xml {

namespace {

class string_writer final : public pugi::xml_writer
{
public:
    explicit string_writer(std::string &output)
            : m_output(output)
    {
    }

    void write(const void *data, std::size_t size) override
    {
        m_output.append(static_cast<const char *>(data), size);
    }

private:
    std::string &m_output;
};

std::string join_values(const std::vector<std::string> &values)
{
    std::string joined;
    for(const std::string &value : values)
    {
        if(!joined.empty())
            joined.push_back('|');
        joined += value;
    }
    return joined;
}

// pugixml writes a carriage return as a reference in an attribute, but as it is in text, where a parser reads it as a line feed.
// Every one left in the output belongs to a value.
std::string with_carriage_returns_as_references(const std::string &text)
{
    std::string referenced;
    referenced.reserve(text.size());
    for(const char character : text)
        if(character == '\r')
            referenced += "&#13;";
        else
            referenced.push_back(character);
    return referenced;
}

struct declared_element
{
    key_path                 path;
    std::vector<std::string> allowed_values;
};

std::vector<declared_element> elements_in_order(const config_space &space)
{
    std::map<std::string, std::vector<std::string>> allowed;
    for(const schema_element &element : space.schema_elements())
        allowed.emplace(element.declared_path().str(), element.allowed_values);
    std::vector<declared_element> elements;
    for(const std::string &path : space.query_context().declared_paths())
        elements.push_back({key_path::parse(path).value(), allowed[path]});
    std::ranges::stable_sort(elements, {}, [](const declared_element &element)
                             { return ordinal_sort_key(element.path.str()); });
    return elements;
}

expected<void, error> validate_template_element(const declared_element &element)
{
    const std::string subject = element.path.str();
    // A declared path is an anchor path: it names elements, never instances, so the
    // template emits each segment verbatim and validates the same text it emits. The
    // document surface reads base_name instead because its input is an instance path.
    for(const std::string &segment : element.path.segments())
        if(!is_valid_xml_name(segment))
            return unexpected(xml_grammar_error(subject, detail::message("segment '{}' is not a valid XML name", segment)));
    return validate_xml_annotations(subject, element.allowed_values);
}

// The public template surface emits the whole schema, so invalid content anywhere
// in it blocks success rather than being skipped over.
expected<void, error> validate_template(const std::vector<declared_element> &elements,
                                        std::string_view                     space_name)
{
    if(auto valid = validate_xml_space_name(space_name); !valid)
        return unexpected(std::move(valid).error());
    for(const declared_element &element : elements)
        if(auto valid = validate_template_element(element); !valid)
            return unexpected(std::move(valid).error());
    return {};
}

}

error xml_incompatible(const std::string &key, std::string reason)
{
    return error{errc::malformed_source,
                 nucleus::format("xml emit: key '{}': {}", detail::displayed_text(key), reason)};
}

std::string document_path_prefix(const std::vector<std::string> &segments,
                                 std::size_t count, bool canonical)
{
    std::string result;
    for(std::size_t index = 0; index < count; ++index)
    {
        if(!result.empty())
            result.push_back(key_path::separator);
        const std::string_view segment = canonical
                ? key_path::base_name(segments[index])
                : segments[index];
        result.append(segment);
    }
    return result;
}

expected<void, error> validate_xml_space_name(std::string_view space_name)
{
    if(!space_name.empty() && !is_valid_xml_name(space_name))
        return unexpected(error{errc::malformed_source, detail::message("xml emit: space name '{}' is not a valid XML name", space_name)});
    return {};
}

expected<std::string, error> serialize_xml(const pugi::xml_document &document,
                                           unsigned int              flags)
{
    std::string   output;
    string_writer writer(output);
    document.save(writer, "  ", flags, pugi::encoding_utf8);
    return with_carriage_returns_as_references(output);
}

expected<std::string, error> render_xml_template(
        const config_space &space, std::string_view space_name)
{
    const std::vector<declared_element> elements = elements_in_order(space);
    if(auto valid = validate_template(elements, space_name); !valid)
        return unexpected(std::move(valid).error());
    document_builder builder{std::string(space_name)};
    for(const declared_element &element : elements)
    {
        const std::string path = element.path.str();
        if(auto opened = builder.open(path, element.path.segments(), element.path.size(), path); !opened)
            return unexpected(std::move(opened).error());
        if(!element.allowed_values.empty())
            builder.put_attribute("allowed", join_values(element.allowed_values));
    }
    return builder.text(pugi::format_default | pugi::format_no_declaration);
}

}
