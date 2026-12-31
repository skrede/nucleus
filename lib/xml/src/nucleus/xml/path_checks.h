#ifndef HPP_GUARD_NUCLEUS_XML_PATH_CHECKS_H
#define HPP_GUARD_NUCLEUS_XML_PATH_CHECKS_H

#include "nucleus/xml/schema_view.h"
#include "nucleus/xml/xml_rendering.h"
#include "nucleus/xml/document_leaves.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"

#include "nucleus/detail/message_format.h"

#include "nucleus/keyspace/key_path.h"

#include <string>
#include <cstddef>
#include <utility>

namespace nucleus::xml {

inline expected<void, error> validate_role(const std::string &key,
                                           const std::string &segment,
                                           const std::string &path,
                                           const schema_role &role)
{
    const bool indexed = key_path::is_indexed_segment(segment);
    if(indexed && !role.repeated)
        return unexpected(xml_incompatible(key, detail::message("ordinal appears on non-repeated schema path '{}'", path)));
    if(!indexed && role.repeated)
        return unexpected(xml_incompatible(key, detail::message("repeated schema path '{}' lacks a concrete ordinal", path)));
    return {};
}

inline expected<schema_role, error> role_at(const std::string &key,
                                            const key_path    &path,
                                            const schema_view &view)
{
    if(path.empty())
        return unexpected(xml_incompatible(key, "an empty key path has no XML element"));
    schema_role last{};
    for(std::size_t index = 0; index < path.size(); ++index)
    {
        const std::string &segment   = path.segments()[index];
        const std::string  canonical = document_path_prefix(path.segments(), index + 1, true);
        const auto         found     = view.roles.find(canonical);
        if(found == view.roles.end())
            return unexpected(xml_incompatible(key, detail::message("unknown schema path '{}'", canonical)));
        if(auto valid = validate_role(key, segment, canonical, found->second); !valid)
            return unexpected(std::move(valid).error());
        last = found->second;
    }
    return last;
}

inline expected<bool, error> validate_schema_path(const document_leaf &leaf,
                                                  const key_path      &path,
                                                  const schema_view   &view)
{
    const auto role = role_at(leaf.key, path, view);
    if(!role)
        return unexpected(role.error());
    const std::string canonical = document_path_prefix(path.segments(), path.size(), true);
    if(leaf.values.empty() && !role->structural)
        return unexpected(xml_incompatible(leaf.key, detail::message("schema path '{}' has no children and cannot be an empty container", canonical)));
    if(!leaf.values.empty() && role->structural)
        return unexpected(xml_incompatible(leaf.key, detail::message("schema path '{}' is structural and cannot carry a scalar", canonical)));
    if(role->primary && path.size() == 1)
        return unexpected(xml_incompatible(leaf.key, "a primary key has no XML container"));
    return role->primary;
}

// The reader gives an ordinal only to an element that the schema declares repeated.
inline expected<void, error> validate_unindexed(const std::string &key, const key_path &path)
{
    for(std::size_t index = 0; index < path.size(); ++index)
        if(key_path::is_indexed_segment(path.segments()[index]))
            return unexpected(xml_incompatible(key, detail::message("the space declares no repeated element, so no document gives '{}' an ordinal", document_path_prefix(path.segments(), index + 1, true))));
    return {};
}

// A keyed instance named by ordinal has no name to write, and a document without one reads as content of every instance.
inline expected<void, error> validate_keyed_instance(const std::string &key,
                                                     const key_path    &path,
                                                     const key_path    &keyed)
{
    if(keyed.empty() || path.size() < keyed.size())
        return {};
    const std::string container = document_path_prefix(path.segments(), keyed.size(), true);
    if(container != keyed.str())
        return {};
    return validate_role(key, path.segments()[keyed.size() - 1], container, {});
}

}

#endif
