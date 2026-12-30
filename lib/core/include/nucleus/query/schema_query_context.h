#ifndef HPP_GUARD_NUCLEUS_QUERY_SCHEMA_QUERY_CONTEXT_H
#define HPP_GUARD_NUCLEUS_QUERY_SCHEMA_QUERY_CONTEXT_H

#include "nucleus/query/node_role.h"

#include "nucleus/identity.h"

#include "nucleus/schema/schema.h"
#include "nucleus/schema/projection.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/keyspace/canonical_path.h"

#include <map>
#include <span>
#include <string>
#include <vector>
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
    // config_space::query_context() is the only caller that knows owners; without them owner_of() finds none.
    // Both spans are borrowed only for construction.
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
            const std::string path = el.declared_path().str();
            // By the canonical declared path, so that a keyref node leads to its identity namespace.
            if(!el.keyref_into.empty())
                m_keyref_into.emplace(path, el.keyref_into);
            if(el.repeated && el.merge != merge_mode::replace_by_ordinal)
                if(const std::string field = detail::merge_key_field(identity_groups, path); !field.empty())
                    m_merge_identifiers.emplace(path, extended_path(path, field));
            if(!el.identity)
                continue;
            m_pkey_path      = path;
            m_pkey_field     = el.name;
            m_pkey_container = el.container().str();
        }
    }

    // Looks up the schema-authoritative role for a canonical path; node_role::leaf for an undeclared one.
    node_role role_of(std::string_view canonical_path) const
    {
        const std::string path(canonical_path);
        if(!path.empty() && path == m_pkey_path)
            return node_role::primary_key;
        if(m_projection.is_repeated_container(path))
            return node_role::repeated_container;
        return m_projection.is_container(path) ? node_role::container : node_role::leaf;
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
        return m_projection.is_repeated_container(canonical_path);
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

    // The declared path of the identifier by which the entries of a repeated element merge; nullopt for any other path.
    std::optional<std::string> merge_identifier_of(std::string_view canonical_path) const
    {
        const auto found = m_merge_identifiers.find(canonical_path);
        return found == m_merge_identifiers.end() ? std::nullopt : std::optional<std::string>(found->second);
    }

    // The leaf segment of the primary key element (e.g. "name").
    std::string_view primary_key_field() const { return m_pkey_field; }

    // The container path that holds the primary key (e.g. "cluster/server").
    std::string_view primary_key_container() const { return m_pkey_container; }

    std::string canonicalize(std::string_view resolved_path) const { return m_projection.canonical(resolved_path).declared; }

    // Every path that the schema declares, by an element or by its path, with every path that leads to one; sorted.
    std::vector<std::string> declared_paths() const { return m_projection.declared_paths(); }

    // Why `key` cannot name an instance of `container`; nullopt when it can.
    std::optional<std::string> key_fault(std::string_view container, std::string_view key) const { return m_projection.key_fault(container, key); }

private:
    schema_projection                               m_projection;
    std::map<std::string, owner_token, std::less<>> m_owners;
    // Identity namespaces by name, and keyref canonical declared path -> namespace name.
    std::map<std::string, identity_group_spec, std::less<>> m_namespaces;
    std::map<std::string, std::string, std::less<>>         m_keyref_into;
    std::map<std::string, std::string, std::less<>>         m_merge_identifiers;
    std::string                                             m_pkey_path;
    std::string                                             m_pkey_field;
    std::string                                             m_pkey_container;
};

}

#endif
