#ifndef HPP_GUARD_NUCLEUS_RESOLVE_KEY_ACCEPTANCE_H
#define HPP_GUARD_NUCLEUS_RESOLVE_KEY_ACCEPTANCE_H

#include "nucleus/resolve/schema_gate.h"
#include "nucleus/resolve/instance_name.h"
#include "nucleus/resolve/thrown_refusal.h"
#include "nucleus/resolve/typed_conversion.h"

#include "nucleus/format.h"

#include "nucleus/detail/emission_record.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/keyspace.h"

#include "nucleus/schema/schema.h"
#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/converter_registry.h"

#include "nucleus/utility/display_controls.h"

#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <algorithm>

namespace nucleus {

// Judges the name of a selected instance as a load judges the text of the key field, for the artifacts that write it there. The
// verdict on the rest of the content, which the added key can change, counts too.
class key_acceptance
{
public:
    key_acceptance(const keyspace &building, const schema_gate &gate, const schema_registry &schema, const converter_registry &converters)
            : m_building(building)
            , m_gate(gate)
            , m_schema(schema)
            , m_converters(converters)
    {
    }

    detail::emission_record record_of(const instance_name &name, std::vector<std::string> marks) const
    {
        detail::emission_record record;
        record.marks          = std::move(marks);
        record.without_schema = m_schema.surface().empty();

        const auto key = std::ranges::find_if(m_schema.elements(), &schema_element::identity);
        if(key == m_schema.elements().end())
            return record;
        record.keyed_container = key->container().str();
        record.key_field       = key->declared_path().str();
        record.unwritten       = name.unwritten();
        if(record.unwritten)
            record.unwritten->refusal = refusal_of(*key, record.unwritten->name);
        if(key->required && name.finds_no_value())
            record.required_without_name = record.key_field;
        return record;
    }

private:
    const keyspace           &m_building;
    const schema_gate        &m_gate;
    const schema_registry    &m_schema;
    const converter_registry &m_converters;

    std::optional<std::string> refusal_of(const schema_element &key, const std::string &name) const
    {
        const std::optional<std::string> fault = fault_of(key, name);
        if(!fault)
            return std::nullopt;
        return nucleus::format("does not take the name '{}' of the selected instance: {}", detail::displayed_text(name), *fault);
    }

    std::optional<std::string> fault_of(const schema_element &key, const std::string &name) const
    {
        if(auto unusable = m_schema.key_fault(key.container().str(), name))
            return unusable;
        keyspace written = m_building;
        written.set(key.declared_path(), value::owned(name));
        if(auto refused = refusal_or_exception([&]
                                               { return gate_fault(written); }))
            return refused;
        const converter_registry::converter *converter = converter_for(key, m_converters);
        if(converter == nullptr)
            return std::nullopt;
        auto converted = (*converter)(name);
        return converted ? std::nullopt : std::optional<std::string>(detail::displayed_text(converted.error()));
    }

    std::optional<std::string> gate_fault(const keyspace &written) const
    {
        auto judged = m_gate.validate(written);
        return judged ? std::nullopt : std::optional<std::string>(std::move(judged).error().message);
    }
};

}

#endif
