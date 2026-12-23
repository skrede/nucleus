#ifndef HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_PREVIEW_H
#define HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_PREVIEW_H

#include "nucleus/resolve/cli_ordinal.h"
#include "nucleus/resolve/strain_ledger.h"
#include "nucleus/resolve/container_marks.h"
#include "nucleus/resolve/leaf_list_forms.h"
#include "nucleus/resolve/preview_content.h"
#include "nucleus/resolve/composed_content.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/content_admission.h"
#include "nucleus/resolve/ordinal_compaction.h"
#include "nucleus/resolve/strain_layer_rules.h"
#include "nucleus/resolve/content_composition.h"
#include "nucleus/resolve/strain_scope_bounds.h"
#include "nucleus/resolve/reference_resolution.h"

#include "nucleus/expected.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"

#include "nucleus/schema/schema.h"
#include "nucleus/schema/schema_registry.h"

#include "nucleus/tokenizer/tokenizer.h"
#include "nucleus/tokenizer/resolve_error.h"
#include "nucleus/tokenizer/tree_tokenizer.h"
#include "nucleus/tokenizer/substitution_budget.h"
#include "nucleus/tokenizer/tree_tokenizer_registry.h"

#include <set>
#include <limits>
#include <string>
#include <cassert>
#include <cstddef>
#include <utility>
#include <functional>
#include <string_view>

namespace nucleus {

// What an instance loads in the field, and whether that is not its folded own value: content of a higher rank replaced it, or
// the scope admits another own value or none.
struct loading_value
{
    bool         changed;
    std::string  written;
    token_result text;
};

// What an instance would hold if the load selected it, worked out apart, so that the load itself neither sees nor pays for it
// from its own expansion budget. The view holds the instance's own content and what its composition and the deferred argv ordinals
// touch; anything else that a reference reads is laid when it is read.
class strain_preview
{
public:
    strain_preview(const keyspace &building, const provenance &prov, const schema_registry &schema, const container_marks &marks,
                   const keyed_merge_state &keyed, const strain_ledger &ledger, const displaced_values &displaced, const cli_ordinal &overrides,
                   const tree_tokenizer_registry &tokenizers, const substitution_budget &load_budget, const leaf_list_forms &lists)
            : m_content(building, prov, displaced, keyed)
            , m_schema(schema)
            , m_marks(marks)
            , m_keyed(keyed)
            , m_ledger(ledger)
            , m_lists(lists)
            , m_overrides(overrides)
            , m_installed(tokenizers)
            , m_load_budget(load_budget)
            , m_view()
            , m_chosen()
            , m_repeated()
    {
    }

    void open()
    {
        m_content.open();
        m_repeated = m_schema.repeated_container_paths();
    }

    // Why it has none is the error: no own value that the scope admits, or a reference that does not resolve. A token of the host stays
    // in the text, since no tokenizer of the host is called for an instance that the load did not ask for.
    loading_value value_of(const sliced_container &sliced, const std::string &key, const key_path &field, std::string_view folded,
                           const strain_scope_bounds &scope)
    {
        const key_path &container = sliced.container;
        const key_path  leaf      = container.join(field);
        m_chosen                  = m_content.neighborhood(m_schema, m_overrides, container, key);
        m_view                    = m_content.laid(m_chosen);
        const composed_instance   composed{own_prefix_of(container, key), key, &scope};
        const content_composition composition = composing(m_view);
        const auto                own         = composition.own_value(composed, container.child(key).join(field));
        if(!own)
            return {true, {}, unexpected(resolve_error(resolve_errc::missing_field, "no own value"))};
        auto content = composition.compose(composed, {m_repeated, m_chosen.merged, m_lists.indexed_leaves()});
        if(!content)
            return {false, {}, unexpected(resolve_error(resolve_errc::missing_field, content.error().message))};
        ordinal_compaction(content.value().collections).compact(content.value());
        lay(m_view, std::move(content).value());
        // An override of an ordinal that this instance lacks is refused only for the selected one.
        static_cast<void>(m_overrides.apply(m_view.building, m_view.origins, m_view.replaced));
        m_marks.withdrawn_from(m_view.building, m_view.origins);
        const value *loading = m_view.building.find(leaf);
        std::string  written = loading != nullptr ? std::string(loading->text()) : std::string{};
        const bool   changed = own->val.text() != folded || rank_at(leaf.str()) != own->prov.rank;
        return {changed, std::move(written), resolved(scope, leaf)};
    }

private:
    static constexpr std::size_t copied_bytes_cap = std::size_t{1} << 20;

    preview_content                m_content;
    const schema_registry         &m_schema;
    const container_marks         &m_marks;
    const keyed_merge_state       &m_keyed;
    const strain_ledger           &m_ledger;
    const leaf_list_forms         &m_lists;
    const cli_ordinal             &m_overrides;
    const tree_tokenizer_registry &m_installed;
    const substitution_budget     &m_load_budget;
    preview_part                   m_view;
    preview_selection              m_chosen;
    std::set<std::string>          m_repeated;

    content_composition composing(const preview_part &part) const { return {part.building, part.origins, m_schema, m_keyed, part.displaced, m_ledger}; }

    static void lay(preview_part &part, composed_content &&content)
    {
        part.building = keyspace{};
        part.origins  = provenance{};
        part.replaced = std::move(content.replaced);
        lay_content(std::move(content), part.building, part.origins);
    }

    // The own value loads unless an entry of a higher rank holds the leaf.
    std::size_t rank_at(const std::string &path) const
    {
        const origin *recorded = m_view.origins.of(path);
        return recorded != nullptr ? recorded->rank : std::numeric_limits<std::size_t>::max();
    }

    token_result resolved(const strain_scope_bounds &scope, const key_path &leaf)
    {
        const auto reach = [&](const key_path &target)
        { lay_read(scope, target); };
        const tree_tokenizer_registry tokenizers = m_installed.without_host_calls(key_reads(reach));
        substitution_budget           budget(m_load_budget.cap);
        return reference_resolution(m_view.building, tokenizers, budget).resolved(leaf, copied_bytes_cap, reach);
    }

    // Read as the scope leaves it for this instance, which depends on the path, its displaced versions and the instance's layers alone.
    void lay_read(const strain_scope_bounds &scope, const key_path &target)
    {
        const std::string path = target.str();
        if(m_view.building.contains(target) || preview_content::covers(m_chosen, path) || !m_schema.canonical(path).key.empty())
            return;
        preview_selection alone;
        m_content.lay_read(alone, path, m_lists.indexed_lists());
        if(const std::string merged = m_keyed.unnamed_around(path); !merged.empty())
            alone.merged.insert(merged);
        m_chosen.paths.insert(path);
        preview_part part    = m_content.laid(alone);
        auto         content = composing(part).compose({{}, {}, &scope}, {m_repeated, alone.merged, m_lists.indexed_leaves()});
        if(!content)
            return;
        ordinal_compaction(content.value().collections).compact(content.value());
        lay(part, std::move(content).value());
        m_marks.withdrawn_from(part.building, part.origins);
        if(const value *held = part.building.find(target))
        {
            const origin *recorded = part.origins.of(path);
            assert(recorded != nullptr && "a stored path without provenance");
            m_view.building.set(target, *held);
            m_view.origins.record(path, *recorded);
        }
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
