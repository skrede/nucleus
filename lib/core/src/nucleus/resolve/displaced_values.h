#ifndef HPP_GUARD_NUCLEUS_RESOLVE_DISPLACED_VALUES_H
#define HPP_GUARD_NUCLEUS_RESOLVE_DISPLACED_VALUES_H

#include "nucleus/resolve/resolve_types.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"

#include <vector>
#include <cstddef>

namespace nucleus {

struct displaced_value
{
    key_path path;
    value    val;
    origin   prov;
};

// What a layer replaced as a whole: one instance, or one leaf list. An empty container element replaces nothing as a whole, so
// it is never the sweeper.
struct swept_unit
{
    key_path    unit;
    std::size_t swept_by;
    bool        swept_by_chain;
};

// The fold displaces and sweeps before any scope policy is known, so every displaced value and every sweep,
// an empty one included, is kept until the slice decides which layers were admissible.
// Recorded in fold order, which puts the later of two displaced versions of one path after the earlier.
class displaced_values
{
public:
    displaced_values() = default;

    void record(const key_path &path, const keyspace &building, const provenance &prov)
    {
        const value  *held  = building.find(path);
        const origin *where = prov.of(path.str());
        if(held == nullptr || where == nullptr)
            return;
        m_displaced.push_back(displaced_value{path, held->to_owned(), *where});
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
