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
#include <optional>
#include <algorithm>
#include <string_view>

namespace nucleus {

// Runs before pruning, so every strain is still visible. A value that holds a reference, that content naming no instance replaces, or
// that the scope keeps out of its instance is compared as it would load.
class strain_unique_fields
{
    struct stated_value
    {
        std::string                key;
        std::string                written;
        std::optional<std::string> text;
        bool                       above_defining;
        bool                       changed;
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
        bool opened = false;
        for(const schema_element &el : m_schema.elements())
            if(compared_in(el, sliced.container))
                if(auto compared = check_field(sliced, el.declared_path(), opened); !compared)
                    return compared;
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

    // A container carries no value to compare.
    bool compared_in(const schema_element &el, const key_path &container) const
    {
        if(!el.unique || el.identity || multiplying_scope(m_schema.elements(), el.container()) != container)
            return false;
        return !m_schema.is_container(el.declared_path().str());
    }

    // Content that names no instance at the field may replace an instance's own value, and the scope may keep out an own value
    // written above the instance's defining layer, literal or not, so only then is a set of literals previewed.
    expected<void, resolve_fold_error> check_field(const sliced_container &sliced, const key_path &declared, bool &opened)
    {
        const key_path            field      = declared.relative_to(sliced.container);
        std::vector<stated_value> stated     = stated_values(sliced, field);
        const bool                changeable = m_building.contains(declared) || std::ranges::any_of(stated, &stated_value::above_defining);
        const bool                literals   = std::ranges::none_of(stated, refers);
        if(!changeable)
            if(auto written = check_shared(sliced.container, field, stated, false); !written)
                return written;
        if(stated.size() < 2 || (literals && !changeable))
            return {};
        if(!std::exchange(opened, true))
            m_preview.open();
        resolve(stated, sliced, field, literals);
        if(changeable)
            if(auto written = check_shared(sliced.container, field, stated, false); !written)
                return written;
        return check_shared(sliced.container, field, stated, true);
    }

    std::vector<stated_value> stated_values(const sliced_container &sliced, const key_path &field) const
    {
        std::vector<stated_value> stated;
        for(const auto &[key, _] : sliced.strains)
        {
            const key_path own = sliced.container.child(key).join(field);
            if(const value *v = m_building.find(own))
                stated.push_back({key, std::string(v->text()), std::string(v->text()), m_layer_rules.above_defining_layer(sliced, key, own.str()), false});
        }
        return stated;
    }

    // An instance without a value there once selected is left out, except that a set of literals keeps as written each one whose
    // folded own value is what loads.
    void resolve(std::vector<stated_value> &stated, const sliced_container &sliced, const key_path &field, bool literals)
    {
        for(stated_value &each : stated)
        {
            const auto defining = m_selection.defining_layer(sliced.container, sliced.strains, each.key);
            if(!defining)
            {
                if(!literals)
                    each.text.reset();
                continue;
            }
            loading_value loading = m_preview.value_of(sliced, each.key, field, each.written, m_layer_rules.scope_of(sliced, each.key, defining.value()));
            each.changed          = loading.changed;
            if(literals && !loading.changed)
                continue;
            if(loading.changed)
                each.written = std::move(loading.written);
            each.text = loading.text ? std::optional<std::string>(std::move(loading.text).value()) : std::nullopt;
        }
    }

    // Before anything resolves, two values that nothing changed are compared as written.
    static const std::string *compared_text(const stated_value &each, bool resolved)
    {
        if(!resolved)
            return each.changed ? nullptr : &each.written;
        return each.text ? &each.text.value() : nullptr;
    }

    // A token left in a resolved text is one that only the host can resolve, so the text alone does not show that two values are one.
    static expected<void, resolve_fold_error>
    check_shared(const key_path &container, const key_path &field, const std::vector<stated_value> &stated, bool resolved)
    {
        std::map<std::pair<std::string, std::string>, std::pair<std::vector<std::string>, bool>> shared;
        for(const stated_value &each : stated)
        {
            const std::string *text = compared_text(each, resolved);
            if(text == nullptr)
                continue;
            auto &[keys, referred] = shared[{*text, holds_token(*text) ? each.written : std::string{}}];
            keys.push_back(each.key);
            referred = referred || each.changed || refers(each);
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
