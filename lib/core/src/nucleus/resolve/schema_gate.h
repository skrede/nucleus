#ifndef HPP_GUARD_NUCLEUS_RESOLVE_SCHEMA_GATE_H
#define HPP_GUARD_NUCLEUS_RESOLVE_SCHEMA_GATE_H

#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/container_marks.h"
#include "nucleus/resolve/keyspace_values.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/storage_shape.h"

#include "nucleus/schema/group_enforcer.h"
#include "nucleus/schema/schema_enforcer.h"
#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/violation_report.h"
#include "nucleus/schema/schema_validation.h"

#include <map>
#include <span>
#include <string>
#include <vector>
#include <utility>
#include <functional>

namespace nucleus {

// Produces the transient config the group pass walks. Injected rather than
// built here: config's snapshot constructor is private and the resolution
// context is its only friend, so the gate cannot mint one itself.
using config_snapshot_fn = std::function<config(std::map<std::string, std::string> values)>;

// The content gate: the step that makes the schema authoritative over VALUES at
// resolve time. It BORROWS the folded keyspace, the schema it gates against, and the
// record of which keyed containers were satisfied structurally by the slice. Content given in
// place of the folded keyspace is held to the same record.
class schema_gate
{
public:
    schema_gate(const keyspace &building, const schema_registry &schema,
                const std::vector<std::string> &keyed_satisfied,
                const container_marks          &marks,
                config_snapshot_fn              snapshot)
            : m_building(building)
            , m_schema(schema)
            , m_keyed_satisfied(keyed_satisfied)
            , m_marks(marks)
            , m_snapshot_cb(std::move(snapshot))
    {
    }

    expected<void, resolve_fold_error> validate() const { return validate(m_building); }

    // The unknown-path and required-field checks run ONLY when the schema
    // declares a surface: a host that registers no schema gets no content gate,
    // because an empty schema is not a claim that nothing is allowed. The group
    // pass is orthogonal and runs whenever any group is registered -- a
    // root-anchored host-validator valve carries no element surface yet must
    // still enforce.
    expected<void, resolve_fold_error> validate(const keyspace &content) const
    {
        const std::vector<key_path> paths = content.paths();
        if(auto shape = validate_storage_shape(paths); !shape)
            return unexpected(std::move(shape).error());

        const bool has_groups = !m_schema.constraint_groups().empty() || !m_schema.identity_groups().empty();
        if(m_schema.surface().empty() && !has_groups)
            return {};

        const schema_validation             checked = m_schema.surface().empty()
                            ? schema_validation{}
                            : schema_enforcer::validate(m_schema, content, m_keyed_satisfied, m_marks.withdrawn());
        const std::vector<schema_violation> grouped = group_violations(content, has_groups);
        if(checked && grouped.empty())
            return {};
        const std::span<const schema_violation> ungrouped = checked ? std::span<const schema_violation>{} : checked.error();
        return unexpected(error{errc::schema_violation, violation_report(m_schema, ungrouped, grouped)});
    }

private:
    const keyspace                 &m_building;
    const schema_registry          &m_schema;
    const std::vector<std::string> &m_keyed_satisfied;
    const container_marks          &m_marks;
    config_snapshot_fn              m_snapshot_cb;

    // Container-scoped constraint and identity groups enforce over the resolved,
    // sliced tree, on a transient config snapshot so the host-validator valve and
    // member navigation use the real config_node walk. Skipped when no group is
    // declared, so the common case pays nothing. Without a withdrawn mark the two snapshots are equal, so one is built.
    std::vector<schema_violation> group_violations(const keyspace &content, bool has_groups) const
    {
        if(!has_groups)
            return {};
        const config resolved = m_snapshot_cb(owned_values(content));
        if(!m_marks.withdrew_any())
            return group_enforcer::validate(m_schema, resolved);
        return group_enforcer::validate(m_schema, m_snapshot_cb(m_marks.shown_in(owned_values(content))), resolved);
    }
};

}

#endif
