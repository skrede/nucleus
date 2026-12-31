#ifndef HPP_GUARD_NUCLEUS_RESOLVE_ORDINAL_RULE_H
#define HPP_GUARD_NUCLEUS_RESOLVE_ORDINAL_RULE_H

#include "nucleus/detail/message_format.h"

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/canonical_path.h"

#include "nucleus/schema/schema.h"
#include "nucleus/schema/instance_paths.h"
#include "nucleus/schema/schema_registry.h"

#include <set>
#include <string>
#include <optional>
#include <algorithm>
#include <string_view>

namespace nucleus {

// The slice removes the instances that are not selected by their key, so one written by ordinal would stay beside the selected one.
// A load therefore names the instances of the keyed container one way, the way of the first path that names one.
class ordinal_rule
{
public:
    explicit ordinal_rule(const schema_registry &schema)
            : m_first_by_key(false)
            , m_schema(schema)
    {
    }

    void reset()
    {
        m_first.clear();
        m_keyed.clear();
        m_key_field.clear();
        m_repeated = repeated_declared_paths(m_schema);
        for(const schema_element &el : m_schema.elements())
        {
            if(!el.identity)
                continue;
            m_keyed     = el.container().str();
            m_key_field = el.declared_path().str();
        }
    }

    // Why an ordinal in the path, or its way of naming an instance, is refused. The message quotes `written`, the source's own spelling.
    std::optional<std::string> fault(const canonical_path &at, const std::string &written)
    {
        bool        by_ordinal = false;
        std::string declared;
        for(std::string_view rest = at.unified; !rest.empty();)
        {
            const std::string_view segment = rest.substr(0, rest.find(key_path::separator));
            rest.remove_prefix(std::min(rest.size(), segment.size() + 1));
            declared = extended_path(declared, key_path::base_name(segment));
            if(!key_path::is_indexed_segment(segment) || m_repeated.contains(declared))
                continue;
            if(declared != m_keyed)
                return detail::message("path '{}' indexes '{}', which the schema does not declare repeated", written, declared);
            by_ordinal = true;
        }
        return naming_fault(written, !at.key.empty() || at.unified == m_key_field, by_ordinal);
    }

private:
    bool                   m_first_by_key;
    std::string            m_first;
    std::string            m_keyed;
    std::string            m_key_field;
    std::set<std::string>  m_repeated;
    const schema_registry &m_schema;

    std::optional<std::string> naming_fault(const std::string &written, bool by_key, bool by_ordinal)
    {
        if(by_key && by_ordinal)
            return detail::message("path '{}' names an instance of '{}' by its key and by ordinal", written, m_keyed);
        if(!by_key && !by_ordinal)
            return std::nullopt;
        if(m_first.empty())
        {
            m_first        = written;
            m_first_by_key = by_key;
        }
        if(m_first_by_key == by_key)
            return std::nullopt;
        return detail::message("path '{}' names an instance of '{}' {}, and '{}' names one {}: a load names them all one way",
                               written, m_keyed, by_key ? "by its key" : "by ordinal", m_first, by_key ? "by ordinal" : "by its key");
    }
};

}

#endif
