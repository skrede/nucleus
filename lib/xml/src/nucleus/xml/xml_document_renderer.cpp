#include "nucleus/xml/xml_grammar.h"
#include "nucleus/xml/xml_rendering.h"
#include "nucleus/xml/document_builder.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/keyspace/key_path.h"

#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <algorithm>
#include <string_view>

namespace nucleus::xml {

namespace {

// Both end with a separator, and both are empty without a key. A space has at most one, and nothing above it repeats.
struct instance_key
{
    std::string instance;
    std::string text;
};

instance_key key_of(const validated_document_plan &plan)
{
    const auto found = std::ranges::find(plan.entries, true, &validated_document_entry::primary);
    if(found == plan.entries.end())
        return {};
    return {found->parent_path + key_path::separator, found->values.front() + key_path::separator};
}

// The reader puts the text of the key into every path of its instance, and numbers a repeated element after it has judged the length.
std::string path_when_read(const validated_document_entry &entry, const instance_key &key)
{
    const std::string &last = entry.segments.back();
    std::string        path = entry.key.substr(0, entry.key.size() - last.size() + key_path::base_name(last).size());
    if(path.starts_with(key.instance))
        path.insert(key.instance.size(), key.text);
    return path;
}

// The reader takes these two attributes for its own grammar, and a child element of the same name for content.
bool is_directive_attribute(std::string_view name)
{
    return name == "inherit" || name == "extend";
}

xml_representation representation_of(std::string_view name, const std::vector<std::string> &values, bool primary)
{
    if(values.empty())
        return xml_representation::empty_element;
    return primary && !is_directive_attribute(name) ? xml_representation::attribute : xml_representation::element;
}

expected<void, error> append_entry(document_builder &builder, const validated_document_entry &entry, const instance_key &key)
{
    const std::string read_path = path_when_read(entry, key);
    if(entry.representation == xml_representation::empty_element)
        return builder.open_empty(entry.key, entry.segments, read_path);
    const bool        attribute = entry.representation == xml_representation::attribute;
    const std::size_t elements  = entry.segments.size() - (attribute ? 1 : 0);
    if(auto opened = builder.open(entry.key, entry.segments, elements, read_path); !opened)
        return opened;
    if(attribute)
        builder.put_attribute(entry.segments.back(), entry.values.front());
    else
        builder.put_value(entry.values.front());
    return {};
}

}

bool entry_matches_parent(const validated_document_entry &entry,
                          const std::vector<std::string> &parent)
{
    if(entry.segments.size() <= parent.size())
        return false;
    for(std::size_t index = 0; index < parent.size(); ++index)
        if(key_path::base_name(entry.segments[index]) != parent[index])
            return false;
    return true;
}

expected<validated_document_entry, error> make_document_entry(
        const std::string &key, const key_path &path,
        std::vector<std::string> values, bool primary)
{
    if(auto valid = validate_xml_name_segments(key, path.segments()); !valid)
        return unexpected(std::move(valid).error());
    if(auto valid = validate_xml_stored_values(key, values); !valid)
        return unexpected(std::move(valid).error());
    const auto              &segments       = path.segments();
    const xml_representation representation = representation_of(segments.back(), values, primary);
    return validated_document_entry{key, std::move(values), segments,
                                    document_path_prefix(segments, segments.size(), true),
                                    document_path_prefix(segments, segments.size() - 1, false),
                                    representation, primary};
}

expected<void, error> validate_primary_cardinality(
        const validated_document_plan &plan)
{
    std::set<std::string> parents;
    for(const validated_document_entry &entry : plan.entries)
    {
        if(!entry.primary)
            continue;
        if(entry.values.size() != 1 || !parents.insert(entry.parent_path).second)
            return unexpected(xml_incompatible(
                    entry.key, "primary-key container carries more than one value"));
    }
    return {};
}

expected<std::string, error> render_validated_document(
        const validated_document_plan &plan)
{
    const instance_key key = key_of(plan);
    document_builder   builder(plan.space_name);
    for(const validated_document_entry &entry : plan.entries)
        if(auto appended = append_entry(builder, entry, key); !appended)
            return unexpected(std::move(appended).error());
    return builder.text(pugi::format_default);
}

}
