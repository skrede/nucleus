#ifndef HPP_GUARD_NUCLEUS_RESOLVE_FOLD_ENTRY_H
#define HPP_GUARD_NUCLEUS_RESOLVE_FOLD_ENTRY_H

#include "nucleus/resolve/layer_fold.h"
#include "nucleus/resolve/cli_ordinal.h"
#include "nucleus/resolve/keyed_divert.h"
#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/strain_ledger.h"
#include "nucleus/resolve/repeated_sweep.h"
#include "nucleus/resolve/container_marks.h"
#include "nucleus/resolve/entry_admission.h"
#include "nucleus/resolve/displaced_values.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/repeated_placement.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"
#include "nucleus/keyspace/canonical_path.h"

#include "nucleus/schema/schema_registry.h"

#include "nucleus/tokenizer/tokenizer.h"
#include "nucleus/tokenizer/token_resolution.h"
#include "nucleus/tokenizer/tokenizer_registry.h"
#include "nucleus/tokenizer/substitution_budget.h"
#include "nucleus/tokenizer/tree_tokenizer_registry.h"

#include <string>
#include <utility>
#include <optional>

namespace nucleus {

// Every repeated path, leaf or container, is stored as indexed scalars such as config/tag[0];
// no collection map is used.
class fold_entry
{
public:
    fold_entry(layer_fold &layers, repeated_sweep &sweep, cli_ordinal &cli,
               keyed_divert &divert, keyspace &building, provenance &prov,
               const schema_registry &schema, const tokenizer_registry &tokenizer,
               const tree_tokenizer_registry &tree_tokenizer,
               substitution_budget &budget, displaced_values &displaced, container_marks &marks,
               strain_ledger &ledger, const keyed_merge_state &keyed)
            : m_cli(cli)
            , m_layers(layers)
            , m_building(building)
            , m_divert(divert)
            , m_provenance(prov)
            , m_tokenizer(tokenizer)
            , m_tree_tokenizer(tree_tokenizer)
            , m_budget(budget)
            , m_displaced(displaced)
            , m_ledger(ledger)
            , m_schema(schema)
            , m_keyed(keyed)
            , m_placement(layers, sweep, schema)
            , m_admission(schema, cli, sweep, marks)
    {
    }

    void reset() { m_admission.reset(); }

    expected<void, resolve_fold_error>
    fold_one(const keyspace_entry &entry, const layered_handle &layer)
    {
        auto parsed = parse_path(entry, layer);
        if(!parsed)
            return unexpected(parsed.error());
        const auto admitted = m_admission.admits_path(parsed.value(), m_layers.repeated_containers(), entry, layer);
        if(!admitted)
            return unexpected(admitted.error());
        if(!admitted.value())
            return {};
        auto expanded = expand(entry, layer);
        if(!expanded)
            return unexpected(expanded.error());
        if(!m_admission.admits_key_value(parsed.value(), entry.value.text(), expanded.value()))
            return {};
        const auto deferred = m_cli.defer(parsed.value(), m_layers.repeated_containers(), m_layers.lists(), entry, expanded.value(), layer);
        if(!deferred)
            return unexpected(deferred.error());
        return deferred.value() ? note_override(entry, layer) : store(parsed.value(), entry, expanded.value(), layer);
    }

    void close_layer(const layered_handle &layer) { m_placement.close_layer(layer, m_cli, m_keyed); }

    expected<void, resolve_fold_error> verdict(expected<void, resolve_fold_error> folded) const { return m_admission.verdict(std::move(folded)); }

    expected<void, resolve_fold_error> settle_keys(expected<void, resolve_fold_error> resolved, const std::string &chosen)
    {
        return m_admission.settle_keys(std::move(resolved), m_building, chosen);
    }

private:
    cli_ordinal                   &m_cli;
    layer_fold                    &m_layers;
    keyspace                      &m_building;
    keyed_divert                  &m_divert;
    provenance                    &m_provenance;
    const tokenizer_registry      &m_tokenizer;
    const tree_tokenizer_registry &m_tree_tokenizer;
    substitution_budget           &m_budget;
    displaced_values              &m_displaced;
    strain_ledger                 &m_ledger;
    const schema_registry         &m_schema;
    const keyed_merge_state       &m_keyed;
    repeated_placement             m_placement;
    entry_admission                m_admission;

    expected<std::string, resolve_fold_error>
    expand(const keyspace_entry &entry, const layered_handle &layer)
    {
        token_result expanded = layer.origin_file
                ? resolve_tokens(entry.value.text(), m_tokenizer, *layer.origin_file,
                                 m_budget, &m_tree_tokenizer)
                : resolve_tokens(entry.value.text(), m_tokenizer, m_budget,
                                 &m_tree_tokenizer);
        if(!expanded)
            return unexpected(error{errc::unresolved_token, nucleus::format("source '{}': token resolution failed for key '{}': {}", layer.label, entry.path, expanded.error().message)});
        return std::move(expanded).value();
    }

    static expected<key_path, resolve_fold_error>
    parse_path(const keyspace_entry &entry, const layered_handle &layer)
    {
        auto parsed = key_path::parse(entry.path);
        if(!parsed)
            return unexpected(error{errc::malformed_source, nucleus::format("source '{}': malformed key path '{}': {}", layer.label, entry.path, parsed.error())});
        return std::move(parsed).value();
    }

    // An override gives a list one of its forms as any other entry of the layer does.
    expected<void, resolve_fold_error> note_override(const keyspace_entry &entry, const layered_handle &layer)
    {
        const key_path &path = m_cli.latest();
        return m_layers.lists().note(path.str(), m_schema.canonical_text(path), entry, layer.label, false);
    }

    // What is not parked as an override names its instances, so a plain ordinal stands for the bracketed one from here on.
    expected<void, resolve_fold_error>
    store(const key_path &written, const keyspace_entry &entry, std::string &text, const layered_handle &layer)
    {
        const auto path = m_cli.addressed(written, m_layers.repeated_containers(), entry, layer);
        if(!path)
            return unexpected(path.error());
        const auto claimed = intercept(path.value(), entry, text, layer);
        if(!claimed)
            return unexpected(claimed.error());
        if(!claimed.value())
            store_plainly(path.value(), text, layer);
        return {};
    }

    // The first interceptor to claim the entry ends its fold and may have moved out of `text`.
    expected<bool, resolve_fold_error>
    intercept(const key_path &path, const keyspace_entry &entry, std::string &text,
              const layered_handle &layer)
    {
        const canonical_path at = m_schema.canonical(path.str());
        if(!at.key.empty())
            m_ledger.note(at.key, introduced_path(path, at.declared, text), layer);
        auto diverted = m_divert.divert(path, entry, text, layer);
        if(!diverted || diverted.value())
            return diverted;
        return m_placement.place(path, at, entry, text, layer);
    }

    // A repeated leaf written without an ordinal stands for the one that its placement is about to mint.
    std::string introduced_path(const key_path &path, const std::string &declared, const std::string &text) const
    {
        std::string written = path.str();
        if(const std::string *collection = m_keyed.collection_of(declared))
            return m_keyed.introduced_instance(*collection, declared, written, text);
        if(key_path::is_indexed_segment(path.leaf()) || !m_layers.lists().declares(declared))
            return written;
        const auto &minted = m_layers.state().leaf_ordinals;
        const auto  next   = minted.find(written);
        return written + "[" + std::to_string(next == minted.end() ? 0 : next->second) + "]";
    }

    void store_plainly(const key_path &path, std::string &text, const layered_handle &layer)
    {
        m_displaced.record(path, m_building, m_provenance);
        m_building.set(path, value::owned(std::move(text)));
        m_provenance.record(path.str(), origin{layer.rank, layer.label, layer.owner, layer.inheritance_layer});
    }
};

}

#endif
