#ifndef HPP_GUARD_NUCLEUS_QUERY_SCHEMA_QUERY_CONTEXT_H
#define HPP_GUARD_NUCLEUS_QUERY_SCHEMA_QUERY_CONTEXT_H

#include "nucleus/query/node_role.h"

#include "nucleus/identity.h"

#include "nucleus/schema/schema.h"
#include "nucleus/schema/projection.h"
#include "nucleus/schema/identity_group.h"

#include <map>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <optional>
#include <functional>
#include <string_view>

namespace nucleus {

// Self-contained join snapshot that carries schema authority into a query without
// storing any cross-registry pointer; copied into the selector by value, it may
// safely outlive the config_space it was built from.
class schema_query_context
{
public:
    // Constructed by config_space::query_context() — the sole caller with access
    // to the claim ledger. Elements span is borrowed only for construction;
    // owner_by_canonical_path is moved in.
    schema_query_context(std::span<const schema_element>                 elements,
                         std::map<std::string, owner_token, std::less<>> owner_by_canonical_path,
                         schema_projection                               projection,
                         std::span<const identity_group_spec>            identity_groups = {})
            : m_projection(std::move(projection))
            , m_owners(std::move(owner_by_canonical_path))
    {
        for(const identity_group_spec &g : identity_groups)
            m_namespaces.emplace(g.name, g);

        for(const schema_element &el : elements)
        {
            const std::string dp = el.declared_path().str();
            const std::string cp = el.container().str();

            // Index keyref leaves by their canonical declared path so a keyref node
            // can be dereferenced into its named identity namespace.
            if(!el.keyref_into.empty())
                m_keyref_into.emplace(dp, el.keyref_into);

            if(el.identity)
            {
                m_roles[dp]      = node_role::primary_key;
                m_pkey_field     = el.name;
                m_pkey_container = cp;
            }
            else if(el.repeated)
            {
                bool has_children = false;
                for(const schema_element &other : elements)
                {
                    if(other.container().str() == dp)
                    {
                        has_children = true;
                        break;
                    }
                }
                m_roles[dp] = has_children ? node_role::repeated_container
                                           : node_role::leaf;
                if(has_children)
                    m_repeated_containers.insert(dp);
            }
            else
            {
                bool has_children = false;
                for(const schema_element &other : elements)
                {
                    if(other.container().str() == dp)
                    {
                        has_children = true;
                        break;
                    }
                }
                m_roles[dp] = has_children ? node_role::container : node_role::leaf;
            }
        }
    }

    // Looks up the schema-authoritative role for a canonical path.
    // Returns node_role::leaf for paths not in the role index.
    node_role role_of(std::string_view canonical_path) const
    {
        auto it = m_roles.find(canonical_path);
        return it != m_roles.end() ? it->second : node_role::leaf;
    }

    // Returns the owner token for a canonical declared path, if one was recorded.
    std::optional<owner_token> owner_of(std::string_view canonical_path) const
    {
        auto it = m_owners.find(canonical_path);
        if(it != m_owners.end())
            return it->second;
        return std::nullopt;
    }

    // True when the canonical path is a declared repeated container.
    bool is_repeated_container(std::string_view canonical_path) const
    {
        return m_repeated_containers.contains(std::string(canonical_path));
    }

    // The identity group a keyref leaf (by canonical declared path) points into, or
    // nullptr when the path is not a declared keyref. Used by follow_keyref().
    const identity_group_spec *keyref_target(std::string_view canonical_path) const
    {
        auto it = m_keyref_into.find(canonical_path);
        if(it == m_keyref_into.end())
            return nullptr;
        auto ns = m_namespaces.find(it->second);
        return ns == m_namespaces.end() ? nullptr : &ns->second;
    }

    // The leaf segment of the primary key element (e.g. "name").
    std::string_view primary_key_field() const { return m_pkey_field; }

    // The container path that holds the primary key (e.g. "cluster/server").
    std::string_view primary_key_container() const { return m_pkey_container; }

    std::string canonicalize(std::string_view resolved_path) const { return m_projection.canonical(resolved_path).declared; }

private:
    schema_projection                               m_projection;
    std::map<std::string, node_role, std::less<>>   m_roles;
    std::map<std::string, owner_token, std::less<>> m_owners;
    std::set<std::string>                           m_repeated_containers;
    // Identity namespaces by name, and keyref canonical declared path -> namespace name.
    std::map<std::string, identity_group_spec, std::less<>> m_namespaces;
    std::map<std::string, std::string, std::less<>>         m_keyref_into;
    std::string                                             m_pkey_field;
    std::string                                             m_pkey_container;
};

}

#endif
