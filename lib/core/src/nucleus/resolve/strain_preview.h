#ifndef HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_PREVIEW_H
#define HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_PREVIEW_H

#include "nucleus/resolve/cli_ordinal.h"
#include "nucleus/resolve/preview_reads.h"
#include "nucleus/resolve/strain_ledger.h"
#include "nucleus/resolve/override_index.h"
#include "nucleus/resolve/container_marks.h"
#include "nucleus/resolve/leaf_list_forms.h"
#include "nucleus/resolve/preview_content.h"
#include "nucleus/resolve/displaced_values.h"
#include "nucleus/resolve/content_admission.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/strain_layer_rules.h"
#include "nucleus/resolve/preview_composition.h"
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

#include <limits>
#include <string>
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
// from its own expansion budget. The view holds the instance's own content and what its composition touches; anything else that a
// reference reads is laid when it is read.
class strain_preview
{
public:
    strain_preview(const keyspace &building, const provenance &prov, const schema_registry &schema, const container_marks &marks,
                   const keyed_merge_state &keyed, const strain_ledger &ledger, const displaced_values &displaced, const cli_ordinal &overrides,
                   const tree_tokenizer_registry &tokenizers, const substitution_budget &load_budget, const leaf_list_forms &lists)
            : m_schema(schema)
            , m_overrides(overrides, schema)
            , m_content(building, prov, displaced, keyed, m_overrides)
            , m_composition(schema, marks, keyed, ledger, m_overrides, lists)
            , m_reads(m_content, m_composition, keyed, m_overrides, lists)
            , m_installed(tokenizers)
            , m_load_budget(load_budget)
            , m_view()
            , m_chosen()
    {
    }

    // The parts read each other, so a copy or a move would leave them reading the source's.
    strain_preview(const strain_preview &)            = delete;
    strain_preview &operator=(const strain_preview &) = delete;
    strain_preview(strain_preview &&)                 = delete;
    strain_preview &operator=(strain_preview &&)      = delete;
    ~strain_preview()                                 = default;

    void open()
    {
        m_overrides.open();
        m_content.open();
        m_composition.open();
        m_reads.clear();
    }

    // Drops what the previews share, which is of no use once all of them are compared.
    void close() { m_reads.clear(); }

    // Why it has none is the error: no own value that the scope admits, or a reference that does not resolve. A token of the host stays
    // in the text, since no tokenizer of the host is called for an instance that the load did not ask for.
    loading_value value_of(const sliced_container &sliced, const std::string &key, const key_path &field, std::string_view folded,
                           const strain_scope_bounds &scope)
    {
        const key_path &container      = sliced.container;
        const key_path  leaf           = container.join(field);
        m_chosen                       = m_content.neighborhood(m_schema, container, key);
        const preview_part      stored = m_content.laid(m_chosen);
        const composed_instance composed{own_prefix_of(container, key), key, &scope};
        const auto              own = m_composition.over(stored).own_value(composed, container.child(key).join(field));
        if(!own)
            return {true, {}, unexpected(resolve_error(resolve_errc::missing_field, "no own value"))};
        auto settled = m_composition.settled(stored, m_chosen, composed);
        if(!settled)
            return {false, {}, unexpected(resolve_error(resolve_errc::missing_field, settled.error().message))};
        m_view               = std::move(settled).value();
        const value *loading = m_view.building.find(leaf);
        std::string  written = loading != nullptr ? std::string(loading->text()) : std::string{};
        const bool   changed = own->val.text() != folded || rank_at(leaf.str()) != own->prov.rank;
        return {changed, std::move(written), resolved(scope, leaf)};
    }

private:
    static constexpr std::size_t copied_bytes_cap = std::size_t{1} << 20;

    const schema_registry         &m_schema;
    override_index                 m_overrides;
    preview_content                m_content;
    preview_composition            m_composition;
    preview_reads                  m_reads;
    const tree_tokenizer_registry &m_installed;
    const substitution_budget     &m_load_budget;
    preview_part                   m_view;
    preview_selection              m_chosen;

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
