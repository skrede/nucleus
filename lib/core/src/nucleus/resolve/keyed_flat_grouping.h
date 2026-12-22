#ifndef HPP_GUARD_NUCLEUS_RESOLVE_KEYED_FLAT_GROUPING_H
#define HPP_GUARD_NUCLEUS_RESOLVE_KEYED_FLAT_GROUPING_H

#include "nucleus/resolve/resolve_types.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"
#include "nucleus/capability.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/key_path.h"

#include <map>
#include <set>
#include <string>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace nucleus {

struct keyed_site
{
    std::string canonical;
    std::string container;
    std::string suffix;
    std::string segment;
};

// In a flat layer the identifier opens each instance of a keyed collection and the fields after it belong to it until the
// next identifier. Every verdict is reached at arrival, so the layer needs no end-of-layer pass.
class keyed_flat_grouping
{
    enum class form
    {
        none,
        explicit_ordinal,
        plain
    };

    struct container_state
    {
        form                  written;
        std::string           first_path;
        std::size_t           identifiers;
        std::string           early_path;
        std::string           early_field;
        std::set<std::string> fields;
    };

public:
    void reset() { m_containers.clear(); }

    expected<std::size_t, resolve_fold_error>
    slot(const keyed_site &site, const std::string &field, const keyspace_entry &entry, const std::string &label)
    {
        container_state &state   = m_containers[site.container];
        const bool       indexed = key_path::is_indexed_segment(site.segment);
        if(auto mixed = form_fault(state, indexed ? form::explicit_ordinal : form::plain, site, entry))
            return unexpected(error{errc::layering_violation, nucleus::format("source '{}': {}", label, *mixed)});
        if(indexed)
        {
            const std::uint64_t ordinal = key_path::ordinal_of(site.segment);
            return static_cast<std::size_t>(ordinal);
        }
        if(site.suffix == field)
            return open(state, site, field, entry, label);
        return join(state, site, field, entry, label);
    }

private:
    std::map<std::string, container_state> m_containers;

    static std::optional<std::string> form_fault(container_state &state, form written, const keyed_site &site, const keyspace_entry &entry)
    {
        if(state.written == form::none)
        {
            state.written    = written;
            state.first_path = entry.path;
        }
        if(state.written == written)
            return std::nullopt;
        return nucleus::format("flat entry '{}' and '{}' address keyed collection '{}' in two forms; one layer uses one form for a "
                               "collection: explicit ordinals or plain entries",
                               entry.path, state.first_path, site.canonical);
    }

    static expected<std::size_t, resolve_fold_error>
    open(container_state &state, const keyed_site &site, const std::string &field, const keyspace_entry &entry, const std::string &label)
    {
        if(state.identifiers == 0)
            return state.identifiers++;
        if(!entry.capabilities.supports(capability::duplicate_keys))
            return unexpected(error{errc::layering_violation, nucleus::format("source '{}': flat entry '{}' cannot address keyed "
                                                                              "collection '{}': a source without duplicate_keys can "
                                                                              "supply at most one instance's worth of leaves per layer",
                                                                              label, entry.path, site.canonical)});
        if(!state.early_path.empty())
            return unexpected(error{errc::layering_violation, nucleus::format("source '{}': flat entry '{}' gives field '{}' before the first '{}' identifier "
                                                                              "of keyed collection '{}', and the layer names more than one instance; give "
                                                                              "each instance's identifier before its fields",
                                                                              label, state.early_path, state.early_field, field, site.canonical)});
        state.fields.clear();
        return state.identifiers++;
    }

    static expected<std::size_t, resolve_fold_error>
    join(container_state &state, const keyed_site &site, const std::string &field, const keyspace_entry &entry, const std::string &label)
    {
        if(state.identifiers == 0 && state.early_path.empty())
        {
            state.early_path  = entry.path;
            state.early_field = site.suffix;
        }
        if(!state.fields.insert(site.suffix).second)
            return unexpected(error{errc::layering_violation, nucleus::format("source '{}': flat entry '{}': field '{}' repeated within one instance of "
                                                                              "keyed collection '{}'; give each instance's '{}' identifier before its fields",
                                                                              label, entry.path, site.suffix, site.canonical, field)});
        return state.identifiers == 0 ? 0 : state.identifiers - 1;
    }
};

}

#endif
