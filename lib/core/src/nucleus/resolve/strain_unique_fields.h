#ifndef HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_UNIQUE_FIELDS_H
#define HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_UNIQUE_FIELDS_H

#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/strain_preview.h"
#include "nucleus/resolve/strain_bucketing.h"
#include "nucleus/resolve/strain_selection.h"
#include "nucleus/resolve/strain_layer_rules.h"
#include "nucleus/resolve/strain_scope_bounds.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"
#include "nucleus/strain_scope.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"

#include "nucleus/schema/schema.h"
#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/schema_containers.h"

#include <map>
#include <string>
#include <vector>
#include <utility>
#include <algorithm>
#include <string_view>

namespace nucleus {

// Runs before pruning, so every strain is still visible. A value that holds a reference is compared as it would load.
class strain_unique_fields
{
    struct stated_value
    {
        std::string key;
        std::string written;
        std::string text;
    };

public:
    strain_unique_fields(const keyspace &building, const schema_registry &schema, const strain_selection &selection,
                         const strain_layer_rules &layer_rules, strain_preview &preview)
            : m_preview(preview)
            , m_building(building)
            , m_schema(schema)
            , m_selection(selection)
            , m_layer_rules(layer_rules)
    {
    }

    expected<void, resolve_fold_error>
    check(const sliced_container &sliced)
    {
        const key_path &container = sliced.container;
        bool            opened    = false;
        for(const schema_element &el : m_schema.elements())
        {
            if(!el.unique || el.identity || multiplying_scope(m_schema.elements(), el.container()) != container)
                continue;
            const key_path            field  = el.declared_path().relative_to(container);
            std::vector<stated_value> stated = stated_values(sliced, field);
            if(auto written = check_shared(container, field, stated, false); !written)
                return written;
            if(stated.size() < 2 || std::ranges::none_of(stated, refers))
                continue;
            if(!std::exchange(opened, true))
                m_preview.open();
            resolve(stated, sliced, field);
            if(auto resolved = check_shared(container, field, stated, true); !resolved)
                return resolved;
        }
        return {};
    }

private:
    strain_preview           &m_preview;
    const keyspace           &m_building;
    const schema_registry    &m_schema;
    const strain_selection   &m_selection;
    const strain_layer_rules &m_layer_rules;

    static bool holds_token(std::string_view text) { return text.find("${") != std::string_view::npos; }

    static bool refers(const stated_value &each) { return holds_token(each.written); }

    std::vector<stated_value> stated_values(const sliced_container &sliced, const key_path &field) const
    {
        std::vector<stated_value> stated;
        for(const auto &[key, _] : sliced.strains)
            if(const value *v = m_building.find(sliced.container.child(key).join(field)))
                stated.push_back({key, std::string(v->text()), std::string(v->text())});
        return stated;
    }

    // Keeps the instances that have a value there once selected.
    void resolve(std::vector<stated_value> &stated, const sliced_container &sliced, const key_path &field)
    {
        std::vector<stated_value> resolved;
        for(stated_value &each : stated)
        {
            const auto defining = m_selection.defining_layer(sliced.container, sliced.strains, each.key);
            if(!defining)
                continue;
            auto text = m_preview.value_of(sliced, each.key, field, m_layer_rules.scope_of(sliced, each.key, defining.value()));
            if(text)
                resolved.push_back({std::move(each.key), std::move(each.written), std::move(text).value()});
        }
        stated = std::move(resolved);
    }

    // Two literals are refused before anything resolves. A token left in a resolved text is one that only the host can resolve, so the
    // text alone does not show that two values are one.
    static expected<void, resolve_fold_error>
    check_shared(const key_path &container, const key_path &field, const std::vector<stated_value> &stated, bool resolved)
    {
        std::map<std::pair<std::string, std::string>, std::pair<std::vector<std::string>, bool>> shared;
        for(const stated_value &each : stated)
        {
            auto &[keys, referred] = shared[{each.text, holds_token(each.text) ? each.written : std::string{}}];
            keys.push_back(each.key);
            referred = referred || refers(each);
        }
        for(const auto &[text, holders] : shared)
            if(holders.first.size() > 1 && holders.second == resolved)
                return unexpected(error{errc::layering_violation, nucleus::format("unique field '{}' in container '{}' has duplicate "
                                                                                  "value '{}' across instances: {}",
                                                                                  field.str(), container.str(), text.first, quoted_list(holders.first))});
        return {};
    }
};

}

#endif
