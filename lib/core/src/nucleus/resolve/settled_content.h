#ifndef HPP_GUARD_NUCLEUS_RESOLVE_SETTLED_CONTENT_H
#define HPP_GUARD_NUCLEUS_RESOLVE_SETTLED_CONTENT_H

#include "nucleus/resolve/cli_ordinal.h"
#include "nucleus/resolve/given_lists.h"
#include "nucleus/resolve/ordinal_patch.h"
#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/leaf_list_forms.h"
#include "nucleus/resolve/composed_content.h"
#include "nucleus/resolve/content_admission.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/replacement_index.h"
#include "nucleus/resolve/ordinal_compaction.h"
#include "nucleus/resolve/content_composition.h"
#include "nucleus/resolve/template_inheritance.h"

#include "nucleus/expected.h"

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"

#include "nucleus/schema/schema_registry.h"

#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>

namespace nucleus {

// Puts what the load composes in the place of what the fold stored, and keeps what the later steps ask about it.
class settled_content
{
public:
    settled_content(keyspace &building, provenance &prov, const schema_registry &schema, const keyed_merge_state &keyed, const leaf_list_forms &lists,
                    const cli_ordinal &overrides)
            : m_building(building)
            , m_provenance(prov)
            , m_schema(schema)
            , m_keyed(keyed)
            , m_lists(lists)
            , m_overrides(overrides)
            , m_key()
            , m_wrote_key(false)
            , m_closing()
            , m_twice()
            , m_inherited()
            , m_stored()
            , m_replaced()
            , m_kept_out()
    {
    }

    // Empty when the load names no instance by its key.
    const std::string &key() const { return m_key; }

    // Whether the named instance gives its key field itself.
    bool wrote_key() const { return m_wrote_key; }

    expected<void, resolve_fold_error> settle(const content_composition &composition, const composed_instance &instance)
    {
        const std::set<std::string> repeated = m_schema.repeated_container_paths();
        auto                        content  = composition.compose(instance, {repeated, m_keyed.unnamed(), m_lists.indexed_leaves()});
        if(!content)
            return unexpected(content.error());
        m_closing = content.value().collections;
        for(const ordinal_patch &patch : m_overrides.parked())
            if(!content_admission::admits_override(instance, patch.prov))
                m_kept_out.insert(patch.prov.rank);
        for(const stored_elements &each : m_overrides.stored())
            if(auto seen = m_overrides.seen(each, instance))
                m_stored.push_back(std::move(seen).value());
        const auto named = content.value().values.find(std::string(instance.scope->identity_path));
        m_wrote_key      = named != content.value().values.end() && named->second.own;
        m_key            = instance.key;
        m_building       = keyspace{};
        m_provenance     = provenance{};
        note_inherited(content.value());
        lay(std::move(content).value());
        return {};
    }

    // Without a named instance the stored values stay where the fold put them.
    expected<void, resolve_fold_error> settle_merged(const content_composition &composition, const std::set<std::string> &collections)
    {
        const std::set<std::string> repeated = m_schema.repeated_container_paths();
        auto                        content  = composition.compose_merged({{}, {}, nullptr}, {repeated, collections, m_lists.indexed_leaves()});
        if(!content)
            return unexpected(content.error());
        m_stored = m_overrides.stored();
        lay(std::move(content).value());
        return {};
    }

    // The content that names no instance is consumed. What lies outside the container of the instances is settled as without them.
    expected<void, resolve_fold_error> settle_inherited(const content_composition &composition, template_inheritance &inheritance)
    {
        auto content = inheritance.compose();
        if(!content)
            return unexpected(content.error());
        std::set<std::string> outside = m_keyed.unnamed();
        std::erase_if(outside, [&inheritance](const std::string &collection)
                      { return inheritance.covers(collection); });
        if(auto merged = settle_merged(composition, outside); !merged)
            return merged;
        withdraw(inheritance);
        for(const auto &[unit, precedence] : content.value().replaced.all())
            m_replaced.replace(unit, precedence);
        note_inherited(content.value());
        lay_content(std::move(content).value(), m_building, m_provenance);
        return {};
    }

    // Beside no selected instance only the leaf lists and the collections merged by key close up. The overrides count what the layers wrote, so they are written first.
    // A list given in both forms is refused before any override is.
    expected<void, resolve_fold_error> apply_overrides()
    {
        std::set<std::string> closing = m_key.empty() ? m_lists.indexed_leaves() : m_closing;
        closing.merge(m_keyed.collections());
        auto applied = m_overrides.apply({m_building, m_provenance, m_replaced, closing, m_inherited, m_twice, !m_key.empty()}, m_stored, m_kept_out);
        ordinal_compaction(closing).close(m_building, m_provenance);
        return m_twice.empty() ? applied : unexpected(m_twice.front().refusal);
    }

private:
    keyspace                &m_building;
    provenance              &m_provenance;
    const schema_registry   &m_schema;
    const keyed_merge_state &m_keyed;
    const leaf_list_forms   &m_lists;
    const cli_ordinal       &m_overrides;
    std::string              m_key;
    bool                     m_wrote_key;
    // The declared collections of the selected instance that close up.
    std::set<std::string>           m_closing;
    std::vector<list_in_both_forms> m_twice;
    // What the layers of the overrides gave without naming an instance that inherits it.
    std::set<std::string> m_inherited;
    // What the load sees of the lists that the overrides may address.
    std::vector<stored_elements> m_stored;
    // By the ordinals that the layers wrote.
    replacement_index m_replaced;
    // The ranks of the overrides that the scope policy keeps out of the selected instance.
    std::set<std::size_t> m_kept_out;

    void note_inherited(const composed_content &content)
    {
        std::set<std::size_t> ranks;
        for(const ordinal_patch &patch : m_overrides.parked())
            ranks.insert(patch.prov.rank);
        m_inherited.merge(inherited_from(content, ranks));
    }

    void withdraw(const template_inheritance &inheritance)
    {
        for(const key_path &path : m_building.paths())
            if(const std::string text = path.str(); inheritance.covers(text))
            {
                m_building.remove(path);
                m_provenance.forget(text);
            }
    }

    void lay(composed_content &&content)
    {
        m_replaced = std::move(content.replaced);
        m_twice    = std::move(content.twice);
        lay_content(std::move(content), m_building, m_provenance);
    }
};

}

#endif
