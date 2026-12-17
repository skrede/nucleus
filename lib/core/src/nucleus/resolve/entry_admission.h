#ifndef HPP_GUARD_NUCLEUS_RESOLVE_ENTRY_ADMISSION_H
#define HPP_GUARD_NUCLEUS_RESOLVE_ENTRY_ADMISSION_H

#include "nucleus/resolve/resolve_types.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/canonical_path.h"

#include "nucleus/schema/schema.h"
#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/violation_report.h"
#include "nucleus/schema/schema_validation.h"

#include "nucleus/utility/display_controls.h"

#include <set>
#include <string>
#include <vector>
#include <utility>
#include <optional>
#include <algorithm>
#include <string_view>

namespace nucleus {

// Collects every refused key value of one load, so that one error can report them all.
class entry_admission
{
    struct written_key
    {
        std::string written;
        std::string unified;
        std::string container;
        // Empty when the path names no instance, or names it by the value's own raw text.
        std::string instance;
    };

public:
    explicit entry_admission(const schema_registry &schema)
            : m_schema(schema)
    {
    }

    void reset()
    {
        m_refused.clear();
        m_pending.clear();
    }

    bool admits_key_value(const key_path &path, std::string_view raw, const std::string &text)
    {
        const schema_element *key = primary_key();
        if(key == nullptr || path.leaf() != key->name)
            return true;
        const std::string written = path.str();
        canonical_path    at      = m_schema.canonical(written);
        if(at.declared != key->declared_path().str())
            return true;
        written_key entry{written, std::move(at.unified), key->container().str(), at.key == raw ? std::string{} : std::move(at.key)};
        // What expansion leaves behind is a tree reference, which resolves only after the slice.
        if(text.find("${") == std::string::npos)
            return judge(entry, text);
        m_pending.push_back(std::move(entry));
        return true;
    }

    expected<void, resolve_fold_error> verdict(expected<void, resolve_fold_error> folded) const
    {
        if(m_refused.empty())
            return folded;
        return unexpected(error{errc::schema_violation, violation_report(m_schema, m_refused, {})});
    }

    // Judges the key values that held a reference. One whose leaf is gone belonged to an instance that was not selected.
    expected<void, resolve_fold_error>
    settle_keys(expected<void, resolve_fold_error> resolved, const keyspace &building, const std::optional<std::string> &selection)
    {
        if(!resolved)
            return resolved;
        std::set<std::string> refused;
        for(written_key &entry : m_pending)
        {
            const auto   leaf = key_path::parse(entry.unified);
            const value *held = leaf ? building.find(leaf.value()) : nullptr;
            if(held == nullptr || refused.contains(entry.unified))
                continue;
            if(selection && *selection != entry.instance)
                entry.instance.clear();
            if(!judge(entry, std::string(held->text())))
                refused.insert(entry.unified);
        }
        return verdict(std::move(resolved));
    }

private:
    const schema_registry        &m_schema;
    std::vector<schema_violation> m_refused;
    std::vector<written_key>      m_pending;

    const schema_element *primary_key() const
    {
        const auto key = std::ranges::find_if(m_schema.elements(), [](const schema_element &el)
                                              { return el.identity; });
        return key == m_schema.elements().end() ? nullptr : &*key;
    }

    bool judge(const written_key &entry, const std::string &text)
    {
        std::optional<std::string> fault = m_schema.key_fault(entry.container, text);
        if(!fault && !entry.instance.empty() && entry.instance != text)
            fault = nucleus::format("primary-key value '{}' at '{}' disagrees with the instance '{}' it is written in",
                                    detail::displayed_text(text), detail::displayed_text(entry.written), detail::displayed_text(entry.instance));
        if(!fault)
            return true;
        m_refused.push_back(schema_violation{entry.written, *std::move(fault)});
        return false;
    }
};

}

#endif
