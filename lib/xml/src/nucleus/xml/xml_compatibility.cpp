#include "nucleus/xml/schema_view.h"
#include "nucleus/xml/xml_rendering.h"
#include "nucleus/xml/document_leaves.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/detail/emission_record.h"

#include "nucleus/query/schema_query_context.h"

#include "nucleus/keyspace/key_path.h"

#include <set>
#include <string>
#include <vector>
#include <utility>
#include <string_view>

namespace nucleus::xml {

namespace {
expected<void, error> validate_role(const std::string &key,
                                    const std::string &segment,
                                    const std::string &path,
                                    const schema_role &role)
{
    const bool indexed = key_path::is_indexed_segment(segment);
    if(indexed && !role.repeated)
        return unexpected(xml_incompatible(key, nucleus::format("ordinal appears on non-repeated schema path '{}'", path)));
    if(!indexed && role.repeated)
        return unexpected(xml_incompatible(key, nucleus::format("repeated schema path '{}' lacks a concrete ordinal", path)));
    return {};
}
expected<bool, error> validate_schema_path(const std::string &key,
                                           const key_path    &path,
                                           const schema_view &view)
{
    if(path.empty())
        return unexpected(xml_incompatible(key, "an empty key path has no XML element"));
    std::string canonical;
    schema_role leaf{};
    for(std::size_t index = 0; index < path.size(); ++index)
    {
        const std::string &segment = path.segments()[index];
        canonical                  = document_path_prefix(path.segments(), index + 1, true);
        const auto found           = view.roles.find(canonical);
        if(found == view.roles.end())
            return unexpected(xml_incompatible(key, nucleus::format("unknown schema path '{}'", canonical)));
        if(auto valid = validate_role(key, segment, canonical, found->second); !valid)
            return unexpected(std::move(valid).error());
        leaf = found->second;
    }
    if(leaf.structural)
        return unexpected(xml_incompatible(key, nucleus::format("schema path '{}' is structural and cannot carry a scalar", canonical)));
    if(leaf.primary && path.size() == 1)
        return unexpected(xml_incompatible(key, "a primary key has no XML container"));
    return leaf.primary;
}
error absent_key(const std::string &path)
{
    return xml_incompatible(path, "required primary key is absent");
}
expected<void, error> validate_primary_presence(
        const required_primary &required, const std::set<std::string> &instances,
        const std::set<std::string> &present)
{
    for(const std::string &instance : instances)
        if(!present.contains(instance))
            return unexpected(absent_key(instance + '/' + required.name));
    return {};
}
expected<void, error> validate_required_primary(
        const validated_document_plan &plan, const schema_view &view)
{
    if(!view.required)
        return {};
    auto parsed = key_path::parse(view.required->parent);
    if(!parsed)
        return unexpected(xml_incompatible(view.required->path,
                                           "primary key has no XML container"));
    const auto           &parent = parsed->segments();
    std::set<std::string> instances;
    std::set<std::string> present;
    for(const validated_document_entry &entry : plan.entries)
    {
        if(entry_matches_parent(entry, parent))
            instances.insert(document_path_prefix(entry.segments, parent.size(),
                                                  false));
        if(entry.canonical_path == view.required->path)
            present.insert(entry.parent_path);
    }
    return validate_primary_presence(*view.required, instances, present);
}
expected<void, error> validate_key_text(
        const validated_document_plan &plan, const schema_query_context &context)
{
    for(const validated_document_entry &entry : plan.entries)
        if(entry.primary)
            if(auto fault = context.key_fault(context.primary_key_container(), entry.values.front()))
                return unexpected(xml_incompatible(entry.key, *std::move(fault)));
    return {};
}
template<typename Classifier>
expected<validated_document_entry, error> entry_of(document_leaf leaf, Classifier classify)
{
    auto path = key_path::parse(leaf.key);
    if(!path)
        return unexpected(xml_incompatible(leaf.key, path.error()));
    auto primary = classify(leaf.key, path.value());
    if(!primary)
        return unexpected(std::move(primary).error());
    return make_document_entry(leaf.key, path.value(), std::move(leaf.values), primary.value());
}
template<typename Classifier>
expected<validated_document_plan, error> build_plan(
        const config &config, std::string_view space_name, Classifier classify)
{
    if(auto valid = validate_xml_space_name(space_name); !valid)
        return unexpected(std::move(valid).error());
    auto leaves = document_leaves(config);
    if(!leaves)
        return unexpected(std::move(leaves).error());
    validated_document_plan plan{{}, std::string(space_name)};
    for(document_leaf &leaf : leaves.value())
    {
        auto entry = entry_of(std::move(leaf), classify);
        if(!entry)
            return unexpected(std::move(entry).error());
        plan.entries.push_back(std::move(entry).value());
    }
    if(auto valid = validate_primary_cardinality(plan); !valid)
        return unexpected(std::move(valid).error());
    return plan;
}

}

expected<validated_document_plan, error> validate_document(
        const config &config, const config_space &space,
        std::string_view space_name)
{
    const schema_query_context context = space.query_context();
    const schema_view          view    = view_of(space, context);
    auto                       plan    = build_plan(config, space_name,
                                                    [&view](const std::string &key, const key_path &path)
                                                    { return validate_schema_path(key, path, view); });
    if(!plan)
        return unexpected(std::move(plan).error());
    if(auto valid = validate_required_primary(plan.value(), view); !valid)
        return unexpected(std::move(valid).error());
    if(auto valid = validate_key_text(plan.value(), context); !valid)
        return unexpected(std::move(valid).error());
    return plan;
}

expected<validated_document_plan, error> validate_document_schema_blind(
        const config &config, std::string_view space_name)
{
    if(const std::string &path = detail::emission_record_of(config).required_without_name; !path.empty())
        return unexpected(absent_key(path));
    return build_plan(config, space_name,
                      [](const std::string &, const key_path &)
                              -> expected<bool, error>
                      { return false; });
}

}
