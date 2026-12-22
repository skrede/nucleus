#ifndef HPP_GUARD_NUCLEUS_RESOLVE_SWEEP_INDEX_H
#define HPP_GUARD_NUCLEUS_RESOLVE_SWEEP_INDEX_H

#include "nucleus/resolve/displaced_values.h"

#include "nucleus/keyspace/key_path.h"

#include <map>
#include <set>
#include <string>
#include <vector>
#include <cstddef>

namespace nucleus {

// The sweeps by the unit they replaced, so that one path finds those around it without a scan of all.
class sweep_index
{
public:
    explicit sweep_index(const displaced_values &displaced)
            : m_displaced(displaced)
    {
    }

    void open()
    {
        m_swept_in.clear();
        for(std::size_t i = 0; i < m_displaced.sweeps().size(); ++i)
            m_swept_in[m_displaced.sweeps()[i].unit.str()].push_back(i);
    }

    bool empty() const { return m_swept_in.empty(); }

    const swept_unit &at(std::size_t position) const { return m_displaced.sweeps()[position]; }

    // A unit ends right before a separator or an ordinal bracket, as in the index of the replacements.
    void around(const std::string &path, std::set<std::size_t> &found) const
    {
        for(std::size_t end = 1; end <= path.size(); ++end)
            if(end == path.size() || path[end] == key_path::separator || path[end] == '[')
                if(const auto in = m_swept_in.find(path.substr(0, end)); in != m_swept_in.end())
                    found.insert(in->second.begin(), in->second.end());
    }

private:
    const displaced_values                         &m_displaced;
    std::map<std::string, std::vector<std::size_t>> m_swept_in;
};

}

#endif
