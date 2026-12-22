#ifndef HPP_GUARD_NUCLEUS_SCHEMA_SCHEMA_GROUP_RULES_H
#define HPP_GUARD_NUCLEUS_SCHEMA_SCHEMA_GROUP_RULES_H

#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"
#include "nucleus/schema/constraint_group.h"
#include "nucleus/schema/schema_attach_rules.h"
#include "nucleus/schema/schema_defined_nodes.h"

#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/canonical_path.h"

#include "nucleus/utility/escaped_text.h"

#include <span>
#include <string>
#include <vector>
#include <algorithm>

namespace nucleus {

inline schema_attach_result check_group_member_declared(const constraint_group     &group,
                                                        const key_path             &container,
                                                        const std::string          &member,
                                                        const schema_defined_nodes &defined)
{
    if(defined.contains_text(extended_path(container.str(), member)))
        return {};
    return unexpected(nucleus::format(
            "constraint group '{}' member '{}' is not a declared "
            "element under '{}'",
            escaped_text(group.name), escaped_text(member), escaped_text(container.str())));
}

// A member declaring a bundle stands for every path in the bundle; a bare member
// stands for itself.
inline schema_attach_result check_group_members_declared(const constraint_group     &group,
                                                         const schema_defined_nodes &defined)
{
    const key_path container = group.container();
    if(group.members.empty())
        return unexpected(nucleus::format(
                "constraint group '{}' declares no members", escaped_text(group.name)));
    for(const group_member &m : group.members)
    {
        const std::vector<std::string> names =
                m.bundle.empty() ? std::vector<std::string>{m.name} : m.bundle;
        for(const std::string &n : names)
        {
            if(auto r = check_group_member_declared(group, container, n, defined); !r)
                return r;
        }
    }
    return {};
}

inline schema_attach_result check_group_bound_satisfiable(const constraint_group &group)
{
    if(group.bound == group_bound::at_most || group.count <= group.members.size())
        return {};
    return unexpected(nucleus::format("constraint group '{}' requires {} active members but declares {}",
                                      escaped_text(group.name), group.count, group.members.size()));
}

// Referential integrity for an exclusion/choice group: the anchor container must
// be an already-defined node, and every member (and bundle member) must be a
// declared element under it. A group carrying a host validator skips the member
// checks (the valve reads the resolved container directly). An empty member set
// with no validator is loud.
inline schema_attach_result check_constraint_group(const constraint_group     &group,
                                                   const schema_defined_nodes &defined)
{
    const key_path container = group.container();
    if(!container.empty() && !defined.contains_node(container))
        return unexpected(nucleus::format(
                "constraint group '{}' cannot anchor under undefined keyspace '{}'",
                escaped_text(group.name), escaped_text(container.str())));
    if(group.validator)
        return {};
    if(auto r = check_group_members_declared(group, defined); !r)
        return r;
    return check_group_bound_satisfiable(group);
}

inline schema_attach_result check_identity_members_declared(const identity_group_spec  &group,
                                                            const schema_defined_nodes &defined)
{
    const key_path container = group.container();
    for(const std::string &m : group.members)
    {
        if(!defined.contains_text(extended_path(extended_path(container.str(), m), group.field)))
            return unexpected(nucleus::format(
                    "identity group '{}' member '{}' has no declared identifier "
                    "field '{}'",
                    escaped_text(group.name), escaped_text(m), escaped_text(group.field)));
    }
    return {};
}

inline schema_attach_result check_identity_members_distinct(const identity_group_spec &group)
{
    for(auto m = group.members.begin(); m != group.members.end(); ++m)
        if(std::find(group.members.begin(), m, *m) != m)
            return unexpected(nucleus::format(
                    "identity group '{}' lists member '{}' twice: a member element-type "
                    "contributes its instances to the namespace once",
                    escaped_text(group.name), escaped_text(*m)));
    return {};
}

// A namespace name is a global handle, not a per-container one: a keyref names its
// target group by that name alone, so a second group taking a name already held
// would decide which pool a keyref resolves against by registration order.
inline schema_attach_result check_identity_group_name_unique(
        const identity_group_spec &group, const std::vector<identity_group_spec> &declared)
{
    const auto taken = std::ranges::find_if(
            declared, [&](const identity_group_spec &g)
            { return g.name == group.name; });
    if(taken == declared.end())
        return {};
    return unexpected(nucleus::format(
            "identity group namespace '{}' is already declared: a namespace name "
            "pools one identifier field and cannot name two groups",
            escaped_text(group.name)));
}

// Referential integrity for an identity (key) group: the parent container must be
// defined and every member element-type must declare the identifier field. A
// namespace pooling no members or no field is loud.
inline schema_attach_result check_identity_group(const identity_group_spec  &group,
                                                 const schema_defined_nodes &defined)
{
    const key_path container = group.container();
    if(!container.empty() && !defined.contains_node(container))
        return unexpected(nucleus::format(
                "identity group '{}' cannot anchor under undefined keyspace '{}'",
                escaped_text(group.name), escaped_text(container.str())));
    if(group.members.empty())
        return unexpected(nucleus::format(
                "identity group '{}' declares no members", escaped_text(group.name)));
    if(group.field.empty())
        return unexpected(nucleus::format(
                "identity group '{}' declares no identifier field", escaped_text(group.name)));
    if(auto r = check_identity_members_distinct(group); !r)
        return r;
    return check_identity_members_declared(group, defined);
}

inline std::string merge_key_field(std::span<const identity_group_spec> groups, const std::string &element_path)
{
    for(const identity_group_spec &g : groups)
        for(const std::string &m : g.members)
            if(extended_path(g.container().str(), m) == element_path)
                return g.field;
    return {};
}

// Judged on the finished schema: the identity group that provides the merge key is registered after the element.
inline schema_attach_result check_keyed_merge_identified(std::span<const schema_element>      declared,
                                                         std::span<const identity_group_spec> groups)
{
    for(const schema_element &el : declared)
        if(el.repeated && el.merge != merge_mode::replace_by_ordinal && merge_key_field(groups, el.declared_path().str()).empty())
            return unexpected(nucleus::format(
                    "repeated element '{}' declares a keyed merge mode but no identity group provides its merge key",
                    escaped_text(el.declared_path().str())));
    return {};
}

inline schema_attach_result check_keyed_merge_repeated(std::span<const schema_element> declared)
{
    for(const schema_element &el : declared)
        if(!el.repeated && el.merge != merge_mode::replace_by_ordinal)
            return unexpected(nucleus::format(
                    "element '{}' declares a keyed merge mode but does not repeat: a keyed merge mode needs a repeated element",
                    escaped_text(el.declared_path().str())));
    return {};
}

inline schema_attach_result check_keyed_merge_not_nested(std::span<const schema_element> declared)
{
    for(const schema_element &outer : declared)
        for(const schema_element &inner : declared)
            if(outer.merge != merge_mode::replace_by_ordinal && inner.merge != merge_mode::replace_by_ordinal &&
               inner.declared_path().str().starts_with(outer.declared_path().str() + key_path::separator))
                return unexpected(nucleus::format(
                        "element '{}' declares a keyed merge mode inside keyed collection '{}', whose merge already decides it",
                        escaped_text(inner.declared_path().str()), escaped_text(outer.declared_path().str())));
    return {};
}

}

#endif
