#ifndef HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_PREVIEW_H
#define HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_PREVIEW_H

#include "nucleus/resolve/cli_ordinal.h"
#include "nucleus/resolve/stated_keys.h"
#include "nucleus/resolve/strain_ledger.h"
#include "nucleus/resolve/override_index.h"
#include "nucleus/resolve/container_marks.h"
#include "nucleus/resolve/leaf_list_forms.h"
#include "nucleus/resolve/preview_content.h"
#include "nucleus/resolve/displaced_values.h"
#include "nucleus/resolve/content_admission.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/preview_resolution.h"
#include "nucleus/resolve/strain_layer_rules.h"
#include "nucleus/resolve/preview_composition.h"
#include "nucleus/resolve/strain_scope_bounds.h"

#include "nucleus/expected.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"

#include "nucleus/schema/schema_registry.h"

#include "nucleus/tokenizer/tokenizer.h"
#include "nucleus/tokenizer/resolve_error.h"
#include "nucleus/tokenizer/substitution_budget.h"
#include "nucleus/tokenizer/tree_tokenizer_registry.h"

#include <set>
#include <limits>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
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
// from its own expansion budget.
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
            , m_resolution(schema, m_content, m_composition, keyed, m_overrides, lists, tokenizers, load_budget)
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
        m_resolution.clear();
    }

    // Drops what the previews share, which is of no use once all of them are compared.
    void close() { m_resolution.clear(); }

    // Why it has none is the error: no own value that the scope admits, or a reference that does not resolve. A token of the host stays
    // in the text, since no tokenizer of the host is called for an instance that the load did not ask for.
    loading_value value_of(const sliced_container &sliced, const std::string &key, const key_path &field, std::string_view folded,
                           const strain_scope_bounds &scope)
    {
        const key_path         &container = sliced.container;
        const key_path          leaf      = container.join(field);
        preview_selection       chosen    = m_content.neighborhood(m_schema, container, key);
        const preview_part      stored    = m_content.laid(chosen);
        const composed_instance composed{own_prefix_of(container, key), key, &scope};
        const auto              own = m_composition.over(stored).own_value(composed, container.child(key).join(field));
        if(!own)
            return {true, {}, unexpected(resolve_error(resolve_errc::missing_field, "no own value"))};
        auto settled = m_composition.settled(stored, chosen, composed);
        if(!settled)
            return {false, {}, unexpected(resolve_error(resolve_errc::missing_field, settled.error().message))};
        m_resolution.look_at(std::move(settled).value(), std::move(chosen));
        const value *loading = m_resolution.view().building.find(leaf);
        std::string  written = loading != nullptr ? std::string(loading->text()) : std::string{};
        const bool   changed = own->val.text() != folded || rank_at(leaf.str()) != own->prov.rank;
        return {changed, std::move(written), m_resolution.resolved(scope, leaf)};
    }

    // The layers of `stated` that do not name the instance: their key gives another name in its content, or none that is known without a
    // call to the host. A layer whose content keeps the instance from composing is judged by what the instance holds without it.
    std::set<std::size_t> naming_others(const sliced_container &sliced, const std::string &key, const strain_scope_bounds &scope, const std::vector<stated_key> &stated)
    {
        std::set<std::size_t> others;
        for(const stated_key &each : stated)
            others.insert(each.rank);
        if(!lay(sliced.container, key, scope) && !lay(sliced.container, key, without(scope, others)))
            return others;
        const key_path     identity = key_path::parse(sliced.identity_path).value();
        const token_result name     = m_resolution.meant_at(scope, identity, name_of(sliced.container, key, identity));
        for(const stated_key &each : stated)
            if(const token_result given = m_resolution.meant_at(scope, identity, each.text); name && given && !holds_reference(given.value()) && given.value() == name.value())
                others.erase(each.rank);
        return others;
    }

private:
    const schema_registry &m_schema;
    override_index         m_overrides;
    preview_content        m_content;
    preview_composition    m_composition;
    preview_resolution     m_resolution;

    static strain_scope_bounds without(strain_scope_bounds scope, const std::set<std::size_t> &ranks)
    {
        scope.foreign_ranks.insert(ranks.begin(), ranks.end());
        return scope;
    }

    // Leaves what is looked at as it was when the instance does not compose.
    bool lay(const key_path &container, const std::string &key, const strain_scope_bounds &scope)
    {
        preview_selection chosen  = m_content.neighborhood(m_schema, container, key);
        auto              settled = m_composition.settled(m_content.laid(chosen), chosen, {own_prefix_of(container, key), key, &scope});
        if(!settled)
            return false;
        m_resolution.look_at(std::move(settled).value(), std::move(chosen));
        return true;
    }

    // As the load compares it: the key field that the instance writes itself, or else the key of its paths. Such a field stays in the
    // view whatever ranks above it.
    std::string name_of(const key_path &container, const std::string &key, const key_path &identity) const
    {
        const value *held = m_resolution.view().building.find(identity);
        return held != nullptr && m_content.written(container.child(key).child(identity.leaf())) ? std::string(held->text()) : key;
    }

    // The own value loads unless an entry of a higher rank holds the leaf.
    std::size_t rank_at(const std::string &path) const
    {
        const origin *recorded = m_resolution.view().origins.of(path);
        return recorded != nullptr ? recorded->rank : std::numeric_limits<std::size_t>::max();
    }
};

}

#endif
