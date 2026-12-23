#ifndef HPP_GUARD_NUCLEUS_RESOLVE_ENTRY_ADMISSION_H
#define HPP_GUARD_NUCLEUS_RESOLVE_ENTRY_ADMISSION_H

#include "nucleus/resolve/cli_ordinal.h"
#include "nucleus/resolve/ordinal_rule.h"
#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/repeated_sweep.h"
#include "nucleus/resolve/container_marks.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/canonical_path.h"

#include "nucleus/schema/schema.h"
#include "nucleus/schema/path_admission.h"
#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/violation_report.h"
#include "nucleus/schema/schema_containers.h"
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

// Judges every entry before anything can claim, replace or drop it, and collects the refusals so that one error reports them all.
class entry_admission
{
    struct written_key
    {
        std::string written;
        std::string unified;
        std::string container;
        // Empty when the path names no instance, or names it by the value's own raw text.
        std::string instance;
        bool        named;
    };

public:
    entry_admission(const schema_registry &schema, const cli_ordinal &cli, const repeated_sweep &sweep, container_marks &marks)
            : m_gated(false)
            , m_cli(cli)
            , m_marks(marks)
            , m_sweep(sweep)
            , m_schema(schema)
            , m_ordinals(schema)
    {
    }

    void reset()
    {
        m_gated = !m_schema.surface().empty();
        m_refused.clear();
        m_pending.clear();
        m_ordinals.reset();
    }

    // False when the entry is not stored: its refusal was recorded, or it is an empty element on a container that holds instances,
    // which adds nothing. A path that cannot even be addressed is an error at once.
    expected<bool, resolve_fold_error>
    admits_path(const key_path &path, const std::set<std::string> &repeated, const keyspace_entry &entry, const layered_handle &layer)
    {
        if(!m_gated)
            return true;
        const auto addressed = m_cli.addressed(path, repeated, entry, layer);
        if(!addressed)
            return unexpected(addressed.error());
        const std::string          text  = addressed.value().str();
        const canonical_path       at    = m_schema.canonical(text);
        const bool                 mark  = entry.value.is_empty_element() && names_container(m_schema, at);
        std::optional<std::string> fault = mark ? std::nullopt : path_fault(m_schema, at, path.str());
        if(!fault)
            fault = m_ordinals.fault(at, path.str());
        if(!fault)
            return !mark || admits_mark(at);
        if(auto named = require_instances(addressed.value(), entry, layer); !named)
            return unexpected(named.error());
        m_refused.push_back(schema_violation{text, *std::move(fault)});
        return false;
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
        written_key entry{written, std::move(at.unified), key->container().str(), at.key == raw ? std::string{} : at.key, !at.key.empty()};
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

    // Judges the key values that held a reference. One whose leaf is gone belonged to an instance that was not selected. A `chosen` key
    // that is the unresolved text of a document's name compares with nothing.
    expected<void, resolve_fold_error>
    settle_keys(expected<void, resolve_fold_error> resolved, const keyspace &building, const std::string &chosen)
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
            if(!entry.named && chosen.find("${") == std::string::npos)
                entry.instance = chosen;
            else if(entry.instance != chosen)
                entry.instance.clear();
            if(!judge(entry, std::string(held->text())))
                refused.insert(entry.unified);
        }
        return verdict(std::move(resolved));
    }

private:
    bool                          m_gated;
    const cli_ordinal            &m_cli;
    container_marks              &m_marks;
    const repeated_sweep         &m_sweep;
    const schema_registry        &m_schema;
    ordinal_rule                  m_ordinals;
    std::vector<written_key>      m_pending;
    std::vector<schema_violation> m_refused;

    bool admits_mark(const canonical_path &at)
    {
        if(holds_instances(m_schema.elements(), at.declared))
            return false;
        m_marks.admit();
        return true;
    }

    // A collection merged by key takes an entry without an ordinal, so only the others need one.
    expected<void, resolve_fold_error> require_instances(const key_path &path, const keyspace_entry &entry, const layered_handle &layer) const
    {
        if(!names_container(m_schema, m_schema.canonical(path.str())))
            return {};
        std::set<std::string> by_ordinal = m_schema.repeated_container_paths();
        for(const schema_element &el : m_schema.elements())
            if(el.merge != merge_mode::replace_by_ordinal)
                by_ordinal.erase(el.declared_path().str());
        return m_sweep.require_addressed(by_ordinal, path, entry, layer);
    }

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
