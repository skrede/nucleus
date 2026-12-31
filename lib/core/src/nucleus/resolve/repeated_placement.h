#ifndef HPP_GUARD_NUCLEUS_RESOLVE_REPEATED_PLACEMENT_H
#define HPP_GUARD_NUCLEUS_RESOLVE_REPEATED_PLACEMENT_H

#include "nucleus/resolve/layer_fold.h"
#include "nucleus/resolve/cli_ordinal.h"
#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/repeated_sweep.h"
#include "nucleus/resolve/leaf_list_forms.h"
#include "nucleus/resolve/keyed_merge_state.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"

#include "nucleus/detail/message_format.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/key_path.h"

#include "nucleus/schema/instance_paths.h"
#include "nucleus/schema/path_admission.h"
#include "nucleus/schema/schema_registry.h"

#include <set>
#include <string>
#include <vector>
#include <cstdint>
#include <utility>

namespace nucleus {

class repeated_placement
{
    struct entry_site
    {
        const key_path       &path;
        const keyspace_entry &entry;
        const layered_handle &layer;
        std::string           scope;
        key_path              sweep_unit;
        bool                  scope_is_leaf;
        bool                  empty_container;
    };

public:
    repeated_placement(layer_fold &layers, repeated_sweep &sweep,
                       const schema_registry &schema)
            : m_layers(layers)
            , m_sweep(sweep)
            , m_schema(schema)
    {
    }

    // True when the entry was swept into place and `text` moved out; false leaves `text` untouched
    // for the plain store.
    expected<bool, resolve_fold_error>
    place(const key_path &path, const canonical_path &at, const keyspace_entry &entry,
          std::string &text, const layered_handle &layer)
    {
        const std::string scope = repeated_scope_of(m_layers.repeated_declared(), at.declared);
        if(scope.empty())
            return false;
        // A repeated leaf has no declared sub-structure, so an entry deeper than
        // the leaf itself addresses no instance of it and stores plainly.
        const bool scope_is_leaf = !m_layers.repeated_containers().contains(scope);
        if(scope_is_leaf && at.declared != scope)
            return false;
        entry_site site{path, entry, layer, scope, {}, scope_is_leaf, entry.value.is_empty_element() && names_container(m_schema, at)};
        if(auto swept = sweep_and_store(site, text); !swept)
            return unexpected(swept.error());
        return true;
    }

    // An override names every instance around its field and gives a list one of its forms, as any other entry of the layer does.
    expected<void, resolve_fold_error> note_override(const key_path &path, const keyspace_entry &entry, const layered_handle &layer)
    {
        if(auto addressed = m_sweep.require_addressed(m_layers.repeated_containers(), path, entry, layer); !addressed)
            return unexpected(addressed.error());
        return m_layers.lists().note(path.str(), m_schema.canonical_text(path), entry, layer.label, false);
    }

    // Whether a layer gives a list whole is known once all of its ordinals are. What an element merged by key holds is parked, not stored.
    void close_layer(const layered_handle &layer, cli_ordinal &overrides, const keyed_merge_state &keyed)
    {
        for(const auto &[list, form] : m_layers.lists().forms())
        {
            // Plain entries replaced the lower list as they arrived, so only an override can still ask for them.
            if(!form.indexed && !overrides.any_list_override())
                continue;
            const std::set<std::uint64_t> ordinals = form.indexed ? form.stored : minted(list);
            if(ordinals.empty())
                continue;
            const key_path    unit     = key_path::parse(list).value();
            const std::string declared = m_schema.canonical_text(unit);
            if(keyed.collection_of(declared) != nullptr)
                continue;
            if(overrides.may_override(declared, layer))
                overrides.keep({list, ordinals, layer.rank, layer.inheritance_layer.has_value(), false, form.indexed});
            else if(form.indexed && gives_whole_list(ordinals))
                sweep_once(declared, unit, true, layer);
        }
    }

private:
    layer_fold            &m_layers;
    repeated_sweep        &m_sweep;
    const schema_registry &m_schema;

    std::set<std::uint64_t> minted(const std::string &list) const
    {
        std::set<std::uint64_t> ordinals;
        const auto             &next = m_layers.state().leaf_ordinals;
        if(const auto at = next.find(list); at != next.end())
            for(std::uint64_t i = 0; i != at->second; ++i)
                ordinals.insert(ordinals.end(), i);
        return ordinals;
    }

    expected<void, resolve_fold_error>
    sweep_and_store(entry_site &site, std::string &text)
    {
        if(auto unit = fill_sweep_unit(site); !unit)
            return unexpected(unit.error());
        if(auto addressed = m_sweep.require_addressed(m_layers.repeated_containers(), site.path, site.entry, site.layer); !addressed)
            return unexpected(addressed.error());
        auto target = sweep_target(site);
        if(!target)
            return unexpected(std::move(target).error());
        // An instance that holds only empty container elements replaces no earlier one, and an ordinal on a repeated leaf addresses one
        // element of the list. Such an entry records only the version it overwrites.
        if(!site.empty_container && !(site.scope_is_leaf && key_path::is_indexed_segment(site.path.leaf())))
            sweep_once(site.scope, site.sweep_unit, site.scope_is_leaf, site.layer);
        else
            m_sweep.record_overwritten(target.value());
        m_layers.state().written.insert(target.value().str());
        m_sweep.store_entry(target.value(), std::move(text), site.layer);
        return {};
    }

    expected<void, resolve_fold_error> fill_sweep_unit(entry_site &site) const
    {
        site.sweep_unit = m_sweep.sweep_unit_of(site.path, site.scope, site.scope_is_leaf);
        if(!site.sweep_unit.empty())
            return {};
        return unexpected(error{errc::malformed_source, detail::message("internal invariant violation: no prefix of '{}' canonicalizes "
                                                                        "to its declared repeated scope '{}' in fold()'s sweep",
                                                                        site.entry.path, site.scope)});
    }

    expected<key_path, resolve_fold_error> sweep_target(const entry_site &site)
    {
        if(!site.scope_is_leaf)
            return site.path;
        if(auto noted = m_layers.lists().note(site.path.str(), site.scope, site.entry, site.layer.label); !noted)
            return unexpected(noted.error());
        if(key_path::is_indexed_segment(site.path.leaf()))
            return site.path;
        return repeated_sweep::mint_leaf_ordinal(site.entry, site.sweep_unit.str(),
                                                 site.layer.label,
                                                 m_layers.state().leaf_ordinals);
    }

    // A layer never sweeps away what it wrote itself.
    void sweep_once(const std::string &scope, const key_path &unit, bool scope_is_leaf, const layered_handle &layer)
    {
        auto             &state = m_layers.state();
        const std::string key   = unit.str();
        if(!state.swept.insert(key).second)
            return;
        if(!state.buckets.contains(scope))
            state.buckets[scope] = m_sweep.bucket_by_instance(scope, scope_is_leaf);
        m_sweep.sweep_instance(unwritten(state.buckets[scope][key]), unit, layer);
    }

    std::vector<key_path> unwritten(const std::vector<key_path> &bucket) const
    {
        const auto           &state = m_layers.state();
        std::vector<key_path> earlier;
        for(const key_path &existing : bucket)
            if(!state.written.contains(existing.str()))
                earlier.push_back(existing);
        return earlier;
    }
};

}

#endif
