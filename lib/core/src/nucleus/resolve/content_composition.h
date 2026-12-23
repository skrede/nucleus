#ifndef HPP_GUARD_NUCLEUS_RESOLVE_CONTENT_COMPOSITION_H
#define HPP_GUARD_NUCLEUS_RESOLVE_CONTENT_COMPOSITION_H

#include "nucleus/resolve/stated_keys.h"
#include "nucleus/resolve/sweep_index.h"
#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/strain_ledger.h"
#include "nucleus/resolve/composed_content.h"
#include "nucleus/resolve/displaced_values.h"
#include "nucleus/resolve/content_admission.h"
#include "nucleus/resolve/keyed_composition.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/replacement_index.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"

#include "nucleus/schema/schema_registry.h"

#include <set>
#include <ranges>
#include <string>
#include <cstddef>
#include <utility>
#include <optional>

namespace nucleus {

// Weighs every version of every value, stored or displaced, by one rule: the scope admits it, no admitted layer of a higher
// precedence replaced an instance that encloses it, and of what remains at a path the highest precedence stays.
class content_composition
{
public:
    content_composition(const keyspace &building, const provenance &prov, const schema_registry &schema, const keyed_merge_state &keyed,
                        const displaced_values &displaced, const strain_ledger &ledger)
            : m_building(building)
            , m_provenance(prov)
            , m_schema(schema)
            , m_displaced(displaced)
            , m_admission(schema, ledger)
            , m_merge(schema, keyed, ledger)
    {
    }

    // The stored version of a path is its latest and the displaced ones are read newest first, so the last write of a layer wins.
    expected<composed_content, resolve_fold_error> compose(const composed_instance &instance, const content_reach &reach) const
    {
        composed_content content;
        content.replaced    = m_admission.replacements(instance, m_displaced);
        content.collections = reach.lists;
        for(const key_path &path : m_building.paths())
            if(auto offered = offer(instance, reach.repeated, path.str(), *m_building.find(path), *m_provenance.of(path.str()), content); !offered)
                return unexpected(offered.error());
        for(const displaced_value &each : std::views::reverse(m_displaced.all()))
            if(auto offered = offer(instance, reach.repeated, each.path.str(), each.val, each.prov, content); !offered)
                return unexpected(offered.error());
        if(auto merged = m_merge.compose(instance, reach, content); !merged)
            return unexpected(merged.error());
        return content;
    }

    expected<composed_content, resolve_fold_error> compose_merged(const composed_instance &instance, const content_reach &reach) const
    {
        composed_content content;
        content.replaced    = m_admission.replacements(instance, m_displaced);
        content.collections = reach.lists;
        if(auto merged = m_merge.compose(instance, reach, content); !merged)
            return unexpected(merged.error());
        return content;
    }

    expected<void, resolve_fold_error> check_merged(const composed_instance &instance, const sweep_index &swept) const { return m_merge.check(instance, swept); }

    // The instance's own version at the path that would load if nothing that names no instance ranked above it.
    std::optional<held_value> own_value(const composed_instance &instance, const key_path &own) const
    {
        const replacement_index   replaced = m_admission.replacements(instance, m_displaced);
        const auto                site     = m_admission.site(instance, own.str());
        std::optional<held_value> latest;
        const auto                consider = [&](const value &val, const origin &prov)
        {
            const std::size_t ranked = m_admission.precedence(instance, true, prov.rank);
            if(!latest && content_admission::admits(instance, true, prov.rank, prov.inheritance_layer.has_value()) && replaced.admits(site->unified, ranked))
                latest = held_value{val, prov, ranked, true};
        };
        if(const value *stored = m_building.find(own))
            consider(*stored, *m_provenance.of(own.str()));
        for(const displaced_value &each : std::views::reverse(m_displaced.all()))
            if(each.path == own)
                consider(each.val, each.prov);
        return latest;
    }

private:
    const keyspace         &m_building;
    const provenance       &m_provenance;
    const schema_registry  &m_schema;
    const displaced_values &m_displaced;
    content_admission       m_admission;
    keyed_composition       m_merge;

    static bool identity_leaf(const composed_instance &instance, const content_site &at)
    {
        return instance.scope != nullptr && at.declared == instance.scope->identity_path;
    }

    expected<void, resolve_fold_error> offer(const composed_instance &instance, const std::set<std::string> &repeated, const std::string &path,
                                             const value &val, const origin &prov, composed_content &content) const
    {
        auto at = m_admission.site(instance, path);
        if(!at)
            return {};
        const bool        own    = at->own;
        const std::size_t ranked = m_admission.precedence(instance, own, prov.rank);
        if(!(own && identity_leaf(instance, at.value())) && !content_admission::admits(instance, own, prov.rank, prov.inheritance_layer.has_value()))
            return {};
        if(own)
            note_collections(content, repeated, at->declared);
        if(!content.replaced.admits(at->unified, ranked))
            return {};
        return keep(instance, std::move(at).value(), {val, prov, ranked, own}, content);
    }

    // Equal precedence on both sides means one flat layer that names the instance in one entry and not in the other. A leaf list is one
    // value there, whichever elements each form gives. Empty for a container's mark.
    std::string given_twice(const content_site &at, const held_value &held, composed_content &content) const
    {
        const std::size_t bracket = at.unified.rfind('[');
        if(bracket == std::string::npos)
            return {};
        std::string unit  = at.unified.substr(0, at.unified.back() == ']' ? bracket : std::string::npos);
        bool        twice = false;
        if(unit.size() == bracket)
            twice = content.list_forms.try_emplace({unit, held.precedence}, held.own).first->second != held.own;
        else if(const auto there = content.values.find(unit); there != content.values.end())
            twice = there->second.own != held.own && there->second.precedence == held.precedence;
        return twice && !m_schema.is_container(at.declared) ? unit : std::string{};
    }

    // The identity leaf is read-only: content that names no instance may restate the key, and the instance's own value stays.
    expected<void, resolve_fold_error> keep(const composed_instance &instance, content_site at, held_value held, composed_content &content) const
    {
        const bool identity = identity_leaf(instance, at);
        if(const std::string twice = identity ? std::string{} : given_twice(at, held, content); !twice.empty())
            return unexpected(given_in_both_forms(instance, held.prov.layer, twice));
        const auto [there, stored] = content.values.try_emplace(std::move(at.unified), std::move(held));
        if(stored)
            return {};
        held_value       &kept    = there->second;
        const held_value &own     = held.own ? held : kept;
        const held_value &unnamed = held.own ? kept : held;
        if(identity && held.own != kept.own)
        {
            if(unnamed.precedence > own.precedence && unnamed.val.text() != instance.key)
                return unexpected(read_only_identity(there->first, unnamed.prov.rank));
            if(held.own)
                kept = std::move(held);
            return {};
        }
        if(held.precedence > kept.precedence || (held.precedence == kept.precedence && held.own && !kept.own))
            kept = std::move(held);
        return {};
    }
};

}

#endif
