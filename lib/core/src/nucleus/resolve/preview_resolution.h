#ifndef HPP_GUARD_NUCLEUS_RESOLVE_PREVIEW_RESOLUTION_H
#define HPP_GUARD_NUCLEUS_RESOLVE_PREVIEW_RESOLUTION_H

#include "nucleus/resolve/preview_reads.h"
#include "nucleus/resolve/override_index.h"
#include "nucleus/resolve/leaf_list_forms.h"
#include "nucleus/resolve/preview_content.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/preview_composition.h"
#include "nucleus/resolve/strain_scope_bounds.h"
#include "nucleus/resolve/reference_resolution.h"

#include "nucleus/expected.h"

#include "nucleus/keyspace/key_path.h"

#include "nucleus/schema/schema.h"
#include "nucleus/schema/schema_registry.h"

#include "nucleus/tokenizer/tokenizer.h"
#include "nucleus/tokenizer/resolve_error.h"
#include "nucleus/tokenizer/tree_tokenizer.h"
#include "nucleus/tokenizer/expansion_guard.h"
#include "nucleus/tokenizer/substitution_budget.h"
#include "nucleus/tokenizer/tree_resolver_scope.h"
#include "nucleus/tokenizer/tree_tokenizer_registry.h"

#include <string>
#include <cstddef>
#include <utility>
#include <functional>

namespace nucleus {

// Resolves in the previewed content of one instance, and charges nothing to the budget of the load. The view holds the instance's own
// content and what its composition touches; anything else that a reference reads is laid when it is read.
class preview_resolution
{
public:
    preview_resolution(const schema_registry &schema, const preview_content &content, const preview_composition &composition, const keyed_merge_state &keyed,
                       const override_index &overrides, const leaf_list_forms &lists, const tree_tokenizer_registry &tokenizers, const substitution_budget &load_budget)
            : m_schema(schema)
            , m_reads(content, composition, keyed, overrides, lists)
            , m_installed(tokenizers)
            , m_load_budget(load_budget)
            , m_view()
            , m_chosen()
    {
    }

    void clear() { m_reads.clear(); }

    void look_at(preview_part view, preview_selection chosen)
    {
        m_view   = std::move(view);
        m_chosen = std::move(chosen);
    }

    const preview_part &view() const { return m_view; }

    token_result resolved(const strain_scope_bounds &scope, const key_path &leaf)
    {
        const auto reach = [&](const key_path &target)
        { lay_read(scope, target); };
        const tree_tokenizer_registry tokenizers = m_installed.without_host_calls(key_reads(reach));
        substitution_budget           budget     = m_load_budget.unspent();
        return reference_resolution(m_view.building, tokenizers, budget).resolved(leaf, copied_bytes_cap, reach);
    }

    // What the text would resolve to at the leaf, which keeps the value that it has.
    token_result meant_at(const strain_scope_bounds &scope, const key_path &leaf, const std::string &text)
    {
        const auto reach = [&](const key_path &target)
        { lay_read(scope, target); };
        const tree_tokenizer_registry tokenizers = m_installed.without_host_calls(key_reads(reach));
        substitution_budget           budget     = m_load_budget.unspent();
        reference_resolution          references(m_view.building, tokenizers, budget);
        std::size_t                   copies_left = copied_bytes_cap;
        const auto                    ensure      = [&](const key_path &target) -> expected<void, resolve_error>
        {
            reach(target);
            if(!m_view.building.contains(target))
                return {};
            const token_result read = references.resolved(target, copies_left, reach);
            if(!read)
                return unexpected(read.error());
            if(read.value().size() > copies_left)
                return unexpected(resolve_error(resolve_errc::budget_exceeded, "references copy too much text"));
            copies_left -= read.value().size();
            return {};
        };
        expansion_guard guard;
        return tree_resolver_scope(m_view.building, leaf, budget, guard, ensure, &tokenizers).resolve_value(text);
    }

private:
    static constexpr std::size_t copied_bytes_cap = std::size_t{1} << 20;

    const schema_registry         &m_schema;
    preview_reads                  m_reads;
    const tree_tokenizer_registry &m_installed;
    const substitution_budget     &m_load_budget;
    preview_part                   m_view;
    preview_selection              m_chosen;

    // A path that the composition of the instance covered is absent when the view does not hold it.
    void lay_read(const strain_scope_bounds &scope, const key_path &target)
    {
        const std::string path = target.str();
        if(m_view.building.contains(target) || preview_content::covers(m_chosen, path) || !m_schema.canonical(path).key.empty())
            return;
        m_chosen.paths.insert(path);
        m_reads.read(scope, target, m_view);
    }

    // The tokenizer of a primary key reads its instance's identity and the named field without a reference.
    template<typename reach_fn>
    std::function<void(const tree_access &)> key_reads(const reach_fn &reach) const
    {
        return [this, &reach](const tree_access &access)
        {
            for(const schema_element &el : m_schema.elements())
                if(el.identity && key_path::base_name(el.container().leaf()) == access.category)
                {
                    reach(el.container().child(el.name));
                    reach(el.container().child(std::string(access.field_name)));
                }
        };
    }
};

}

#endif
