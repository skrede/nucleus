#ifndef HPP_GUARD_NUCLEUS_RESOLVE_CONTENT_COMPOSITION_H
#define HPP_GUARD_NUCLEUS_RESOLVE_CONTENT_COMPOSITION_H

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
        if(auto filled = fill(instance, reach, content); !filled)
            return unexpected(content.twice.empty() ? std::move(filled).error() : std::move(content.twice.front().refusal));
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

    expected<void, resolve_fold_error> fill(const composed_instance &instance, const content_reach &reach, composed_content &content) const
    {
        for(const key_path &path : m_building.paths())
            if(auto offered = offer(instance, reach.repeated, path.str(), *m_building.find(path), *m_provenance.of(path.str()), content); !offered)
                return offered;
        for(const displaced_value &each : std::views::reverse(m_displaced.all()))
            if(auto offered = offer(instance, reach.repeated, each.path.str(), each.val, each.prov, content); !offered)
                return offered;
        return m_merge.compose(instance, reach, content);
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
    // value there, whichever elements each form gives, and it is only noted. A container's mark may have both.
    expected<void, resolve_fold_error> require_one_form(const composed_instance &instance, const content_site &at, const held_value &held, composed_content &content) const
    {
        const std::size_t bracket = at.unified.rfind('[');
        if(bracket == std::string::npos || m_schema.is_container(at.declared))
            return {};
        if(at.unified.back() != ']')
        {
            const auto there = content.values.find(at.unified);
            if(there == content.values.end() || there->second.own == held.own || there->second.precedence != held.precedence)
                return {};
            return unexpected(given_in_both_forms(instance, held.prov.layer, at.unified));
        }
        std::string          list = at.unified.substr(0, bracket);
        std::optional<bool> &own  = content.list_forms.try_emplace({list, held.precedence}, held.own).first->second;
        if(!own || *own == held.own)
            return {};
        own.reset();
        error refusal = given_in_both_forms(instance, held.prov.layer, list);
        content.twice.push_back({std::move(list), held.precedence, std::move(refusal)});
        return {};
    }

    // The identity leaf is read-only: the instance's own value stays, whatever ranks above it.
    expected<void, resolve_fold_error> keep(const composed_instance &instance, content_site at, held_value held, composed_content &content) const
    {
        const bool identity = identity_leaf(instance, at);
        if(!identity)
            if(auto one = require_one_form(instance, at, held, content); !one)
                return one;
        const auto [there, stored] = content.values.try_emplace(std::move(at.unified), std::move(held));
        if(stored)
            return {};
        held_value &kept = there->second;
        if(identity && held.own != kept.own)
        {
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
