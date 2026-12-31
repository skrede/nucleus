#ifndef HPP_GUARD_NUCLEUS_RESOLVE_KEYED_FLAT_GROUPING_H
#define HPP_GUARD_NUCLEUS_RESOLVE_KEYED_FLAT_GROUPING_H

#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/repeated_sweep.h"
#include "nucleus/resolve/leaf_list_forms.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"
#include "nucleus/capability.h"

#include "nucleus/detail/message_format.h"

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
    bool        names_instance;
};

struct keyed_slot
{
    std::size_t ordinal;
    std::string suffix;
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
        container_state()
                : written(form::none)
                , identifiers(0)
        {
        }

        form                  written;
        std::string           first_path;
        std::size_t           identifiers;
        std::string           early_path;
        std::string           early_field;
        std::set<std::string> fields;
    };

public:
    explicit keyed_flat_grouping(leaf_list_forms &lists)
            : m_lists(lists)
    {
    }

    void reset()
    {
        m_containers.clear();
        m_leaf_ordinals.clear();
    }

    expected<keyed_slot, resolve_fold_error>
    slot(const keyed_site &site, const std::string &field, const keyspace_entry &entry, const std::string &label, const std::string &declared)
    {
        container_state &state   = m_containers[site.container];
        const bool       indexed = key_path::is_indexed_segment(site.segment);
        if(auto mixed = form_fault(state, indexed ? form::explicit_ordinal : form::plain, site, entry))
            return unexpected(error{errc::layering_violation, detail::message("source '{}': {}", label, *mixed)});
        if(!indexed && site.suffix == field)
            return open(state, site, field, entry, label);
        const std::uint64_t written = indexed ? key_path::ordinal_of(site.segment) : 0;
        const std::size_t   latest  = state.identifiers == 0 ? 0 : state.identifiers - 1;
        keyed_slot          placed{indexed ? static_cast<std::size_t>(written) : latest, site.suffix};
        // Minted before the repeated-field check, so each value of a repeated leaf is a field of its own.
        auto element = list_element(site, std::move(placed), declared, entry, label);
        if(!element || indexed)
            return element;
        return join(state, site, std::move(element).value(), field, entry, label);
    }

private:
    leaf_list_forms                       &m_lists;
    std::map<std::string, std::size_t>     m_leaf_ordinals;
    std::map<std::string, container_state> m_containers;

    // Must agree with repeated_placement: a repeated leaf written without its own ordinal is minted the next one.
    expected<keyed_slot, resolve_fold_error> list_element(const keyed_site &site, keyed_slot placed, const std::string &declared, const keyspace_entry &entry, const std::string &label)
    {
        if(!m_lists.declares(declared))
            return placed;
        const std::string instance = site.container + "[" + std::to_string(placed.ordinal) + "]" + key_path::separator;
        const std::string path     = instance + placed.suffix;
        if(auto noted = m_lists.note(path, declared, entry, label); !noted)
            return unexpected(noted.error());
        if(path.ends_with(']'))
            return placed;
        auto minted = repeated_sweep::mint_leaf_ordinal(entry, path, label, m_leaf_ordinals);
        if(!minted)
            return unexpected(minted.error());
        placed.suffix = minted.value().str().substr(instance.size());
        return placed;
    }

    static std::optional<std::string> form_fault(container_state &state, form written, const keyed_site &site, const keyspace_entry &entry)
    {
        if(state.written == form::none)
        {
            state.written    = written;
            state.first_path = entry.path;
        }
        if(state.written == written)
            return std::nullopt;
        return detail::message("flat entry '{}' and '{}' address keyed collection '{}' in two forms; one layer uses one form for a "
                               "collection: explicit ordinals or plain entries",
                               entry.path, state.first_path, site.canonical);
    }

    static expected<keyed_slot, resolve_fold_error>
    open(container_state &state, const keyed_site &site, const std::string &field, const keyspace_entry &entry, const std::string &label)
    {
        if(state.identifiers == 0)
            return keyed_slot{state.identifiers++, site.suffix};
        if(!entry.capabilities.supports(capability::duplicate_keys))
            return unexpected(error{errc::layering_violation, detail::message("source '{}': flat entry '{}' cannot address keyed "
                                                                              "collection '{}': a source without duplicate_keys can "
                                                                              "supply at most one instance's worth of leaves per layer",
                                                                              label, entry.path, site.canonical)});
        if(!state.early_path.empty())
            return unexpected(error{errc::layering_violation, detail::message("source '{}': flat entry '{}' gives field '{}' before the first '{}' identifier "
                                                                              "of keyed collection '{}', and the layer names more than one instance; give "
                                                                              "each instance's identifier before its fields",
                                                                              label, state.early_path, state.early_field, field, site.canonical)});
        state.fields.clear();
        return keyed_slot{state.identifiers++, site.suffix};
    }

    static expected<keyed_slot, resolve_fold_error>
    join(container_state &state, const keyed_site &site, keyed_slot placed, const std::string &field, const keyspace_entry &entry, const std::string &label)
    {
        if(state.identifiers == 0 && state.early_path.empty())
        {
            state.early_path  = entry.path;
            state.early_field = site.suffix;
        }
        if(!state.fields.insert(placed.suffix).second)
            return unexpected(error{errc::layering_violation, detail::message("source '{}': flat entry '{}': field '{}' repeated within one instance of "
                                                                              "keyed collection '{}'; give each instance's '{}' identifier before its fields",
                                                                              label, entry.path, placed.suffix, site.canonical, field)});
        return placed;
    }
};

}

#endif
