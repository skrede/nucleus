#ifndef HPP_GUARD_NUCLEUS_RESOLVE_DISPLACED_VALUES_H
#define HPP_GUARD_NUCLEUS_RESOLVE_DISPLACED_VALUES_H

#include "nucleus/resolve/resolve_types.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"

#include <string>
#include <vector>
#include <cstddef>

namespace nucleus {

// The unit is what the displacer replaced as a whole: one instance for a repeated sweep, the path
// itself for a plain overwrite. An empty container element of a repeated instance replaces nothing as
// a whole and records no unit, so only its own earlier version comes back.
struct displaced_value
{
    key_path    path;
    value       val;
    origin      prov;
    std::string unit;
    std::size_t displaced_by;
    bool        displaced_by_chain;
};

struct swept_unit
{
    key_path    unit;
    std::size_t swept_by;
    bool        swept_by_chain;
};

// The fold displaces and sweeps before any scope policy is known, so every displaced value and every sweep,
// an empty one included, is kept until the slice decides whether its displacer or sweeper was admissible.
// Recorded in fold order, which puts the later of two displaced versions of one path after the earlier.
class displaced_values
{
public:
    displaced_values() = default;

    void record(const key_path &path, const keyspace &building, const provenance &prov,
                const std::string &unit, const layered_handle &displacer)
    {
        const value  *held  = building.find(path);
        const origin *where = prov.of(path.str());
        if(held == nullptr || where == nullptr)
            return;
        m_displaced.push_back(displaced_value{path, held->to_owned(), *where, unit, displacer.rank,
                                              displacer.inheritance_layer.has_value()});
    }

    void record_sweep(const key_path &unit, const layered_handle &sweeper)
    {
        m_swept.push_back(swept_unit{unit, sweeper.rank, sweeper.inheritance_layer.has_value()});
    }

    void keep(const displaced_value &value) { m_displaced.push_back(value); }

    void keep(const swept_unit &unit) { m_swept.push_back(unit); }

    const std::vector<displaced_value> &all() const { return m_displaced; }

    const std::vector<swept_unit> &sweeps() const { return m_swept; }

private:
    std::vector<displaced_value> m_displaced;
    std::vector<swept_unit>      m_swept;
};

}

#endif
