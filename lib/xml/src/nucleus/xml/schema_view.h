#ifndef HPP_GUARD_NUCLEUS_XML_SCHEMA_VIEW_H
#define HPP_GUARD_NUCLEUS_XML_SCHEMA_VIEW_H

#include "nucleus/config_space.h"

#include "nucleus/query/node_role.h"
#include "nucleus/query/schema_query_context.h"

#include "nucleus/schema/schema.h"

#include <map>
#include <string>
#include <optional>

namespace nucleus::xml {

struct schema_role
{
    bool repeated;
    bool structural;
    bool primary;
};

struct required_primary
{
    std::string path;
    std::string parent;
    std::string name;
};

struct schema_view
{
    std::map<std::string, schema_role> roles;
    std::optional<required_primary>    required;
};

inline bool is_structural(const schema_query_context &context, const std::string &path)
{
    const node_role role = context.role_of(path);
    return role != node_role::leaf && role != node_role::primary_key;
}

inline schema_view view_of(const config_space &space, const schema_query_context &context)
{
    schema_view view;
    for(const schema_element &element : space.schema_elements())
    {
        const std::string path = element.declared_path().str();
        view.roles.emplace(path, schema_role{element.repeated, is_structural(context, path), element.identity});
        if(element.identity && element.required)
            view.required = required_primary{path, element.container().str(), element.name};
    }
    for(const std::string &path : context.declared_paths())
        view.roles.try_emplace(path, schema_role{false, is_structural(context, path), false});
    return view;
}

}

#endif
