#ifndef HPP_GUARD_NUCLEUS_RESOLVE_CLI_ORDINAL_H
#define HPP_GUARD_NUCLEUS_RESOLVE_CLI_ORDINAL_H

#include "nucleus/resolve/given_lists.h"
#include "nucleus/resolve/ordinal_patch.h"
#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/plain_ordinals.h"
#include "nucleus/resolve/leaf_list_forms.h"
#include "nucleus/resolve/ordinal_patches.h"
#include "nucleus/resolve/content_admission.h"
#include "nucleus/resolve/ordinal_instances.h"

#include "nucleus/expected.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/provenance.h"
#include "nucleus/keyspace/canonical_path.h"

#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/schema_containers.h"

#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>
#include <algorithm>

namespace nucleus {

// A bare decimal segment under a repeated container names one of its instances. From argv it overrides a field of an instance that
// exists, which only the slice settles, so such a write is parked until then.
class cli_ordinal
{
public:
    explicit cli_ordinal(const schema_registry &schema)
            : m_schema(schema)
            , m_plain(schema)
            , m_instances(schema)
    {
    }

    void reset()
    {
        m_parked.clear();
        m_stored.clear();
        m_list_overrides.clear();
        m_instances.reset();
    }

    bool any_parked() const { return !m_parked.empty(); }

    // True when the write was parked; false leaves the entry to the fold.
    expected<bool, resolve_fold_error> defer(
            const key_path &path, const std::set<std::string> &repeated, const leaf_list_forms &lists,
            const keyspace_entry &entry, std::string &expanded,
            const layered_handle &layer)
    {
        if(auto held = m_instances.admit(path, layer); !held)
            return unexpected(held.error());
        if(!layer.handle->patches_by_plain_ordinal())
            return false;
        auto spelled = m_plain.bracketed(path, repeated, entry, layer, layer.handle->anchor_depth());
        if(!spelled)
            return unexpected(spelled.error());
        const auto ordinal = spelled.value().ordinal;
        if(!ordinal)
            return false;
        park(*ordinal, std::move(spelled).value(), lists, expanded, layer);
        return true;
    }

    // Which list an override addresses is known only after the fold, so it may be any with that declared path.
    bool may_override(const std::string &declared, const layered_handle &layer) const { return m_list_overrides.contains({layer.rank, declared}); }

    bool any_list_override() const { return !m_list_overrides.empty(); }

    // Keeps what the layer stored of such a list until the overrides are applied.
    void keep(stored_elements each) { m_stored.push_back(std::move(each)); }

    const std::vector<stored_elements> &stored() const { return m_stored; }

    // The same elements by the path that they have in the instance. Nothing where the instance does not see them.
    std::optional<stored_elements> seen(const stored_elements &each, const composed_instance &instance) const
    {
        const canonical_path at  = m_schema.canonical(each.list);
        const bool           own = !instance.own_prefix.empty() && each.list.starts_with(instance.own_prefix);
        if((!at.key.empty() && !own) || !content_admission::admits(instance, own, each.rank, each.chain))
            return std::nullopt;
        return stored_elements{at.unified, each.ordinals, each.rank, each.chain, each.chain && !own, each.indexed};
    }

    // The path of the last write that was parked, every ordinal in brackets.
    const key_path &latest() const { return m_parked.back().path; }

    // The path with each plain ordinal in brackets: node/0/port becomes node[0]/port.
    expected<key_path, resolve_fold_error> addressed(
            const key_path &path, const std::set<std::string> &repeated,
            const keyspace_entry &entry, const layered_handle &layer) const
    {
        if(!plain_ordinals::any(path))
            return path;
        auto spelled = m_plain.bracketed(path, repeated, entry, layer);
        if(!spelled)
            return unexpected(spelled.error());
        return key_path{std::move(spelled).value().segments};
    }

    // `kept_out` holds the ranks of the layers that the scope policy keeps out of what the load gives.
    expected<void, resolve_fold_error> apply(const overridden_content &content, const std::vector<stored_elements> &stored, const std::set<std::size_t> &kept_out) const
    {
        patch_references admitted(m_parked.begin(), m_parked.end());
        std::erase_if(admitted, [&kept_out](const ordinal_patch &patch)
                      { return kept_out.contains(patch.prov.rank); });
        return ordinal_patches(std::move(admitted), stored, content, primary_keyed_container(m_schema.elements())).apply();
    }

    const std::vector<ordinal_patch> &parked() const { return m_parked; }

private:
    const schema_registry       &m_schema;
    plain_ordinals               m_plain;
    ordinal_instances            m_instances;
    std::vector<ordinal_patch>   m_parked;
    std::vector<stored_elements> m_stored;
    // By the rank of the layer and the declared path.
    std::set<std::pair<std::size_t, std::string>> m_list_overrides;

    void park(std::uint64_t ordinal, plain_ordinals::bracketed_path found, const leaf_list_forms &lists, std::string &expanded, const layered_handle &layer)
    {
        key_path          target{std::move(found.segments)};
        const std::string declared = m_schema.canonical_text(target);
        const bool        element  = key_path::is_indexed_segment(target.leaf());
        const bool        appended = !element && lists.declares(declared);
        if(element || appended)
            m_list_overrides.emplace(layer.rank, declared);
        m_parked.push_back(
                {ordinal, std::move(found.container), std::move(target), value::owned(std::move(expanded)),
                 origin{layer.rank, layer.label, layer.owner, layer.inheritance_layer}, std::move(found.plain), appended});
    }
};

}

#endif
