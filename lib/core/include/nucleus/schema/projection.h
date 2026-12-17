#ifndef HPP_GUARD_NUCLEUS_SCHEMA_PROJECTION_H
#define HPP_GUARD_NUCLEUS_SCHEMA_PROJECTION_H

#include "nucleus/schema/schema_defined_nodes.h"

#include "nucleus/keyspace/canonical_path.h"
#include "nucleus/keyspace/key_value_rule.h"

#include <map>
#include <set>
#include <string>
#include <cstddef>
#include <utility>
#include <optional>
#include <string_view>

namespace nucleus {

// A schema-derived view the load fold hands a source (via apply_projection) just
// before pulling, so a document source can distinguish container instances instead
// of collapsing repeated siblings last-wins. Beside the declared nodes it carries one
// fact per container path: the name of its PRIMARY KEY field, so a source emits cluster/server/<name>/... per
// instance rather than overwriting one cluster/server/.... Domain-neutral: only
// keyspace paths and declared field names; an empty projection leaves the default
// structural walk unchanged.
class schema_projection
{
public:
    schema_projection() = default;

    explicit schema_projection(schema_defined_nodes declared)
            : m_declared(std::move(declared))
    {
    }

    // Declares that the container at `container_path` is keyed by the field named
    // `key_field`. The first declaration for a container wins; a container has at
    // most one primary key (the schema enforces this at attach). Both paths count as
    // declared from then on.
    void set_key(std::string container_path, const std::string &key_field)
    {
        if(!m_keys.emplace(container_path, key_field).second)
            return;
        m_declared.insert(extended_path(container_path, key_field));
        if(!container_path.empty())
            m_declared.insert(std::move(container_path));
    }

    // The primary-key field name for a container path, or nullptr when the
    // container is not keyed (the source should fall back to its structural walk).
    const std::string *key_of(std::string_view container_path) const
    {
        auto it = m_keys.find(std::string(container_path));
        return it == m_keys.end() ? nullptr : &it->second;
    }

    // Marks a container path as repeated; a source's walk assigns ordinals to
    // sibling elements at this path. The path counts as declared from then on.
    void set_repeated_container(std::string container_path)
    {
        m_declared.insert(container_path);
        m_repeated_containers.insert(std::move(container_path));
    }

    // True when container_path has been declared as a repeated container.
    bool is_repeated_container(std::string_view container_path) const
    {
        return m_repeated_containers.contains(std::string(container_path));
    }

    bool is_container(const std::string &declared) const { return m_declared.has_child(declared); }

    canonical_path canonical(std::string_view path) const
    {
        return canonical_path_of(
                path, [this](const std::string &container)
                { return key_of(container) != nullptr; },
                [this](const std::string &node)
                { return m_declared.contains_text(node); });
    }

    // Why `key` cannot name an instance of `container`; nullopt when it can.
    std::optional<std::string> key_fault(std::string_view container, std::string_view key) const
    {
        return key_value_fault(container, key, [this](const std::string &node)
                               { return m_declared.contains_text(node); });
    }

    // Declared nodes alone leave a projection empty: without a key or a repeated
    // container there is nothing for a source to tell apart.
    bool empty() const { return m_keys.empty() && m_repeated_containers.empty(); }

    std::size_t size() const { return m_keys.size(); }

private:
    schema_defined_nodes               m_declared;
    std::map<std::string, std::string> m_keys;
    std::set<std::string>              m_repeated_containers;
};

}

#endif
