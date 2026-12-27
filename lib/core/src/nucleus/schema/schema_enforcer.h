#ifndef HPP_GUARD_NUCLEUS_SCHEMA_SCHEMA_ENFORCER_H
#define HPP_GUARD_NUCLEUS_SCHEMA_SCHEMA_ENFORCER_H

#include "nucleus/schema/schema.h"
#include "nucleus/schema/value_pass.h"
#include "nucleus/schema/presence_pass.h"
#include "nucleus/schema/instance_paths.h"
#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/schema_validation.h"

#include "nucleus/expected.h"

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"

#include <string>
#include <vector>
#include <utility>

namespace nucleus {

// Judges the resolved keyspace only: an undeclared path is already refused when its entry arrives, and a `unique` value
// is compared across primary-keyed instances by the slice, which is the last step that sees them all.
class schema_enforcer
{
public:
    // `keyed_satisfied` carries the container paths whose primary-keyed instance
    // the resolve boundary already sliced onto the unified hierarchy: their
    // identity field was consumed (its value named the instance, then the
    // transient segment was stripped), so it is satisfied without appearing as a
    // leaf. `marks` carries the containers that a source reported as present and
    // empty. Callers validating a raw keyspace pass neither.
    static schema_validation
    validate(const schema_registry &schema, const keyspace &resolved,
             const std::vector<std::string> &keyed_satisfied = {},
             const std::vector<std::string> &marks           = {})
    {
        const validation_input in = materialize(schema, resolved, marks);

        std::vector<schema_violation> violations;
        presence_pass::check_unknown_paths(in, violations);
        for(const schema_element &el : schema.elements())
        {
            presence_pass::check_required(in, el, keyed_satisfied, violations);
            value_pass::check_allowed_values(in, el, violations);
        }
        for(const schema_element &el : schema.elements())
            value_pass::check_unique(in, el, violations);

        if(!violations.empty())
            return unexpected(std::move(violations));
        return {};
    }

private:
    static validation_input materialize(const schema_registry          &schema,
                                        const keyspace                 &resolved,
                                        const std::vector<std::string> &marks)
    {
        std::vector<key_path>    paths = resolved.paths();
        std::vector<std::string> keys;
        keys.reserve(paths.size());
        for(const key_path &path : paths)
            keys.push_back(path.str());
        std::vector<std::string> occupied = keys;
        occupied.insert(occupied.end(), marks.begin(), marks.end());
        return {resolved, std::move(paths), std::move(keys), std::move(occupied), schema};
    }
};

}

#endif
