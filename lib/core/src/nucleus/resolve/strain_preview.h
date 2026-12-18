#ifndef HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_PREVIEW_H
#define HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_PREVIEW_H

#include "nucleus/resolve/cli_ordinal.h"
#include "nucleus/resolve/repeated_sweep.h"
#include "nucleus/resolve/container_marks.h"
#include "nucleus/resolve/preview_content.h"
#include "nucleus/resolve/strain_bucketing.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/strain_extraction.h"
#include "nucleus/resolve/strain_layer_rules.h"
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
// from its own expansion budget. The view holds the instance's own content and what its relay and the deferred argv ordinals
// touch; anything else that a reference reads is laid when it is read.
class strain_preview
{
    struct instance
    {
        const key_path            &container;
        const std::string         &key;
        const strain_scope_bounds &scope;
    };

public:
    strain_preview(const keyspace &building, const provenance &prov, const schema_registry &schema, const container_marks &marks,
                   const keyed_merge_state &keyed, const displaced_values &displaced, const cli_ordinal &overrides,
                   const tree_tokenizer_registry &tokenizers, const substitution_budget &load_budget)
            : m_content(building, prov, displaced)
            , m_schema(schema)
            , m_marks(marks)
            , m_keyed(keyed)
            , m_overrides(overrides)
            , m_installed(tokenizers)
            , m_load_budget(load_budget)
            , m_view()
            , m_chosen()
            , m_sweep(m_view.building, m_view.origins, schema, m_view.displaced)
            , m_extraction(m_view.building, m_view.origins, schema, m_sweep, keyed, m_view.displaced)
    {
    }

    void open() { m_content.open(); }

    // Why it has none is the error: no own value that the scope admits, or a reference that does not resolve. A token of the host stays
    // in the text, since no tokenizer of the host is called for an instance that the load did not ask for.
    loading_value value_of(const sliced_container &sliced, const std::string &key, const key_path &field, std::string_view folded,
                           const strain_scope_bounds &scope)
    {
        const key_path &container = sliced.container;
        const key_path  leaf      = container.join(field);
        m_chosen                  = m_content.neighborhood(m_schema, m_overrides, container, key);
        m_view                    = m_content.laid(m_chosen);
        m_extraction.isolate(container, strain_buckets{{key, sliced.strains.at(key)}}, key, scope);
        const key_path own      = container.child(key).join(field);
        const value   *admitted = m_view.building.find(own);
        if(admitted == nullptr)
            return {true, {}, unexpected(resolve_error(resolve_errc::missing_field, "no own value"))};
        const bool        rescoped = admitted->text() != folded;
        const std::size_t own_rank = rank_at(own.str());
        if(auto relayed = m_extraction.relay(container, key, scope); !relayed)
            return {false, {}, unexpected(resolve_error(resolve_errc::missing_field, relayed.error().message))};
        // An override of an ordinal that this instance lacks is refused only for the selected one.
        static_cast<void>(m_overrides.apply(m_view.building, m_view.origins));
        m_marks.withdrawn_from(m_view.building, m_view.origins);
        const value *loading = m_view.building.find(leaf);
        std::string  written = loading != nullptr ? std::string(loading->text()) : std::string{};
        return {rescoped || rank_at(leaf.str()) != own_rank, std::move(written), resolved(instance{container, key, scope}, leaf)};
    }

private:
    static constexpr std::size_t copied_bytes_cap = std::size_t{1} << 20;

    preview_content                m_content;
    const schema_registry         &m_schema;
    const container_marks         &m_marks;
    const keyed_merge_state       &m_keyed;
    const cli_ordinal             &m_overrides;
    const tree_tokenizer_registry &m_installed;
    const substitution_budget     &m_load_budget;
    preview_part                   m_view;
    preview_selection              m_chosen;
    repeated_sweep                 m_sweep;
    strain_extraction              m_extraction;

    // The relay keeps the own value unless an entry of a higher rank already holds the leaf.
    std::size_t rank_at(const std::string &path) const
    {
        const origin *recorded = m_view.origins.of(path);
        return recorded != nullptr ? recorded->rank : std::numeric_limits<std::size_t>::max();
    }

    token_result resolved(const instance &previewed, const key_path &leaf)
    {
        const auto reach = [&](const key_path &target)
        { lay_read(previewed, target); };
        const tree_tokenizer_registry tokenizers = m_installed.without_host_calls(key_reads(reach));
        substitution_budget           budget(m_load_budget.cap);
        return reference_resolution(m_view.building, tokenizers, budget).resolved(leaf, copied_bytes_cap, reach);
    }

    // Read as the scope leaves it for this instance, which depends on the path, its displaced versions and the instance's layers alone.
    void lay_read(const instance &previewed, const key_path &target)
    {
        const std::string path = target.str();
        if(m_view.building.contains(target) || preview_content::covers(m_chosen, path) || !m_schema.canonical(path).key.empty())
            return;
        preview_selection alone;
        m_content.lay(alone, path);
        m_chosen.paths.insert(path);
        preview_part      part = m_content.laid(alone);
        repeated_sweep    sweep(part.building, part.origins, m_schema, part.displaced);
        strain_extraction extraction(part.building, part.origins, m_schema, sweep, m_keyed, part.displaced);
        extraction.isolate(previewed.container, strain_buckets{{previewed.key, {}}}, previewed.key, previewed.scope);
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
