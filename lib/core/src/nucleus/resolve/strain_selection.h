#ifndef HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_SELECTION_H
#define HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_SELECTION_H

#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/strain_ledger.h"
#include "nucleus/resolve/strain_listing.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"

#include "nucleus/detail/message_format.h"

#include "nucleus/keyspace/key_path.h"

#include "nucleus/schema/schema.h"
#include "nucleus/schema/schema_registry.h"

#include <string>
#include <cstddef>
#include <utility>
#include <optional>

namespace nucleus {

class strain_selection
{
public:
    // An empty choice means the container holds no keyed instances and nothing downstream applies to it.
    struct chosen_strain
    {
        std::string chosen;
        std::size_t defining_layer;
    };

    explicit strain_selection(const schema_registry &schema)
            : m_schema(schema)
    {
    }

    // Checked before the per-element loop, which runs only for identity elements and so would never
    // fire when there are none.
    expected<void, resolve_fold_error>
    require_declared_key(const std::optional<std::string> &selection) const
    {
        if(!selection.has_value())
            return {};
        for(const schema_element &el : m_schema.elements())
            if(el.identity)
                return {};
        return unexpected(error{errc::invalid_selection, detail::message("selection '{}' cannot be applied: the schema declares "
                                                                         "no primary key",
                                                                         selection.value())});
    }

    static expected<chosen_strain, resolve_fold_error>
    select(const key_path &container, const strain_ledger &ledger, const std::optional<std::string> &selection)
    {
        if(ledger.strains().empty())
            return unkeyed(container, selection);
        auto chosen = choose(container, ledger, selection);
        if(!chosen)
            return unexpected(chosen.error());
        const std::size_t defining = ledger.strains().at(chosen.value()).first_rank;
        return chosen_strain{std::move(chosen).value(), defining};
    }

private:
    const schema_registry &m_schema;

    static expected<chosen_strain, resolve_fold_error>
    unkeyed(const key_path &container, const std::optional<std::string> &selection)
    {
        if(!selection.has_value())
            return chosen_strain{};
        return unexpected(error{errc::invalid_selection, detail::message("selection '{}' does not match any strain in container "
                                                                         "'{}': the container holds no primary-keyed instances",
                                                                         selection.value(), container.str())});
    }

    static expected<std::string, resolve_fold_error>
    choose(const key_path &container, const strain_ledger &ledger,
           const std::optional<std::string> &selection)
    {
        const auto &strains = ledger.strains();
        if(selection.has_value())
        {
            if(strains.contains(selection.value()))
                return selection.value();
            return unexpected(error{errc::invalid_selection, detail::message("selection '{}' does not match any strain in container "
                                                                             "'{}'; available: {}",
                                                                             selection.value(), container.str(), strain_values(strains))});
        }
        if(strains.size() > 1)
            return unexpected(error{errc::invalid_selection, detail::message("container '{}' holds {} primary-keyed instances ({}) and "
                                                                             "no instance is selected: a config space resolves "
                                                                             "exactly one",
                                                                             container.str(), strains.size(), strain_values(strains))});
        return strains.begin()->first;
    }
};

}

#endif
