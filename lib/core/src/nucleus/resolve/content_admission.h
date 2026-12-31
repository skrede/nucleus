#ifndef HPP_GUARD_NUCLEUS_RESOLVE_CONTENT_ADMISSION_H
#define HPP_GUARD_NUCLEUS_RESOLVE_CONTENT_ADMISSION_H

#include "nucleus/resolve/strain_ledger.h"
#include "nucleus/resolve/displaced_values.h"
#include "nucleus/resolve/replacement_index.h"
#include "nucleus/resolve/strain_scope_bounds.h"

#include "nucleus/error.h"
#include "nucleus/strain_scope.h"

#include "nucleus/detail/message_format.h"

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/provenance.h"
#include "nucleus/keyspace/canonical_path.h"

#include "nucleus/schema/schema_registry.h"

#include <string>
#include <cstddef>
#include <utility>
#include <optional>

namespace nucleus {

// The instance that content is composed for. `own_prefix` ends in a separator and is empty where there is no instance; `key` is empty
// for one named by ordinal; `scope` is null where no scope applies.
struct composed_instance
{
    std::string                own_prefix;
    std::string                key;
    const strain_scope_bounds *scope;

    bool named_by_ordinal() const { return key.empty() && !own_prefix.empty(); }
};

inline std::string own_prefix_of(const key_path &container, const std::string &key) { return extended_path(container.str(), key) + key_path::separator; }

// Where an entry stands once the key segment is gone, and whether it is content of the instance's own.
struct content_site
{
    std::string unified;
    std::string declared;
    bool        own;
};

inline error given_in_both_forms(const composed_instance &instance, const std::string &layer, const std::string &path)
{
    return error{errc::layering_violation, detail::message("source '{}' gives '{}' twice: through the instance '{}' and without naming it", layer, path, instance.key)};
}

class content_admission
{
public:
    content_admission(const schema_registry &schema, const strain_ledger &ledger)
            : m_ledger(ledger)
            , m_schema(schema)
    {
    }

    // Nothing for the content of another instance.
    std::optional<content_site> site(const composed_instance &instance, const std::string &path) const
    {
        canonical_path at = m_schema.canonical(path);
        if(instance.named_by_ordinal())
            return ordinal_site(instance, path, std::move(at));
        const bool named = !at.key.empty();
        if(named && (instance.own_prefix.empty() || !path.starts_with(instance.own_prefix)))
            return std::nullopt;
        return content_site{std::move(at.unified), std::move(at.declared), named};
    }

    static bool admits(const composed_instance &instance, bool own, std::size_t rank, bool chain)
    {
        if(instance.scope == nullptr)
            return true;
        const strain_scope_bounds &scope = *instance.scope;
        if(own)
            return !scope_excludes(scope.policy, rank, scope.defining_layer, scope.competing_layer, scope.wide_ranks);
        return !scope.foreign_ranks.contains(rank) && scope_admits_unnamed(scope, rank, chain);
    }

    // An argv override with a plain ordinal is content that names no instance.
    static bool admits_override(const composed_instance &instance, const origin &prov) { return admits(instance, false, prov.rank, prov.inheritance_layer.has_value()); }

    // Within one document, what names no instance ranks below what the instance holds itself, which makes it inherited content.
    // A flat layer has no such order for an instance named by its key, since both forms supply the one instance. Beside instances
    // named by ordinal such content supplies them all, so there it is inherited whatever gives it.
    std::size_t precedence(const composed_instance &instance, bool own, std::size_t rank) const
    {
        const bool inherited = !own && !instance.own_prefix.empty() && (instance.named_by_ordinal() || m_ledger.document(rank));
        return 2 * rank + (inherited ? 0 : 1);
    }

    // An admitted sweep counts even when an excluded layer had already emptied the instance.
    replacement_index replacements(const composed_instance &instance, const displaced_values &displaced) const
    {
        replacement_index replaced;
        for(const swept_unit &swept : displaced.sweeps())
            if(const auto at = site(instance, swept.unit.str()); at && admits(instance, at->own, swept.swept_by, swept.swept_by_chain))
                replaced.replace(at->unified, precedence(instance, at->own, swept.swept_by));
        return replaced;
    }

private:
    const strain_ledger   &m_ledger;
    const schema_registry &m_schema;

    // An instance named by ordinal stays under its ordinal, so the content that names none is the one that moves.
    static content_site ordinal_site(const composed_instance &instance, const std::string &path, canonical_path at)
    {
        const bool own = path.starts_with(instance.own_prefix);
        return {own ? std::move(at.unified) : instance.own_prefix + path.substr(instance.own_prefix.find('[') + 1), std::move(at.declared), own};
    }
};

}

#endif
