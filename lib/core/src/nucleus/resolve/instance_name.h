#ifndef HPP_GUARD_NUCLEUS_RESOLVE_INSTANCE_NAME_H
#define HPP_GUARD_NUCLEUS_RESOLVE_INSTANCE_NAME_H

#include "nucleus/resolve/stated_keys.h"
#include "nucleus/resolve/resolve_types.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/detail/unwritten_key.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"

#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/violation_report.h"
#include "nucleus/schema/schema_validation.h"

#include "nucleus/tokenizer/tokenizer.h"
#include "nucleus/tokenizer/resolve_error.h"
#include "nucleus/tokenizer/expansion_guard.h"
#include "nucleus/tokenizer/substitution_budget.h"
#include "nucleus/tokenizer/tree_resolver_scope.h"
#include "nucleus/tokenizer/tree_tokenizer_registry.h"

#include "nucleus/utility/display_controls.h"

#include <string>
#include <vector>
#include <utility>
#include <optional>

namespace nucleus {

// The name of the selected instance once references are resolved: what its own key field holds, or else what the key of its paths
// resolves to at that field.
class instance_name
{
public:
    instance_name(const keyspace &building, const schema_registry &schema, const tree_tokenizer_registry &tree_tokenizer)
            : m_own(false)
            , m_building(building)
            , m_schema(schema)
            , m_tree_tokenizer(tree_tokenizer)
            , m_key()
            , m_unwritten()
            , m_identity()
            , m_open()
    {
    }

    // `own` tells whether the instance writes its key field itself; `open` are the stated keys that only resolved references can compare.
    void select(key_path identity, std::string key, bool own, std::vector<stated_key> open)
    {
        m_own      = own;
        m_key      = std::move(key);
        m_identity = std::move(identity);
        m_open     = std::move(open);
    }

    // Reads the settled values, so every reference in them has to be resolved.
    expected<void, resolve_fold_error> compare(substitution_budget &budget)
    {
        if(m_key.empty())
            return {};
        const value       *held = m_building.find(m_identity);
        const token_result name = m_own && held != nullptr ? token_result(std::string(held->text())) : resolved(m_key, budget);
        // A name that nothing compares may stay unresolved, but not because a budget of the load ran out.
        if(!name && (!m_open.empty() || name.error().code == resolve_errc::budget_exceeded))
            return unexpected(unresolved(m_key, name.error()));
        for(const stated_key &each : m_open)
        {
            const token_result stated = resolved(each.text, budget);
            if(!stated)
                return unexpected(unresolved(each.text, stated.error()));
            if(stated.value() != name.value())
                return unexpected(m_own ? read_only_identity(m_identity.str(), each.rank) : disagreement(stated.value(), name.value()));
        }
        if(held == nullptr && name)
            m_unwritten = detail::unwritten_key{m_identity.str(), name.value()};
        return {};
    }

    // Empty when a layer wrote the key field or the key does not resolve.
    const std::optional<detail::unwritten_key> &unwritten() const { return m_unwritten; }

private:
    bool                                 m_own;
    const keyspace                      &m_building;
    const schema_registry               &m_schema;
    const tree_tokenizer_registry       &m_tree_tokenizer;
    std::string                          m_key;
    std::optional<detail::unwritten_key> m_unwritten;
    key_path                             m_identity;
    std::vector<stated_key>              m_open;

    token_result resolved(const std::string &text, substitution_budget &budget) const
    {
        if(!holds_reference(text))
            return text;
        expansion_guard guard;
        return tree_resolver_scope(m_building, m_identity, budget, guard, {}, &m_tree_tokenizer).resolve_value(text);
    }

    error unresolved(const std::string &text, const resolve_error &reason) const
    {
        return {errc::unresolved_token, nucleus::format("reference resolution failed for '{}', given as '{}': {}", m_identity.str(), detail::displayed_text(text), reason.message)};
    }

    error disagreement(const std::string &stated, const std::string &name) const
    {
        const std::string                   path = m_identity.str();
        const std::vector<schema_violation> refused{{path, disagreeing_key(stated, path, name)}};
        return {errc::schema_violation, violation_report(m_schema, refused, {})};
    }
};

}

#endif
