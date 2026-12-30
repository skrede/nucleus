#include "nucleus/xml/path_checks.h"
#include "nucleus/xml/schema_view.h"
#include "nucleus/xml/xml_rendering.h"
#include "nucleus/xml/document_leaves.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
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
    auto primary = classify(leaf, path.value());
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
                                                    [&view](const document_leaf &leaf, const key_path &path)
                                                    { return validate_schema_path(leaf, path, view); });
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
    const detail::emission_record &record = detail::emission_record_of(config);
    if(!record.required_without_name.empty())
        return unexpected(absent_key(record.required_without_name));
    const key_path keyed          = key_path::parse(record.keyed_container).value_or(key_path{});
    const auto     refuse_ordinal = [&](const document_leaf &leaf, const key_path &path) -> expected<bool, error>
    {
        if(auto valid = record.without_schema ? validate_unindexed(leaf.key, path) : validate_keyed_instance(leaf.key, path, keyed); !valid)
            return unexpected(std::move(valid).error());
        return false;
    };
    auto plan = build_plan(config, space_name, refuse_ordinal);
    // Set after the plan is built, since without a schema the key is written as an element.
    if(plan)
        for(validated_document_entry &entry : plan->entries)
            entry.primary = entry.key == record.key_field;
    return plan;
}

}
