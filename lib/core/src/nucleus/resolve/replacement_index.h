#ifndef HPP_GUARD_NUCLEUS_RESOLVE_REPLACEMENT_INDEX_H
#define HPP_GUARD_NUCLEUS_RESOLVE_REPLACEMENT_INDEX_H

#include "nucleus/keyspace/key_path.h"

#include <map>
#include <string>
#include <cstddef>
#include <algorithm>
#include <functional>
#include <string_view>

namespace nucleus {

// The highest precedence that replaced each instance, or each leaf list, whole.
class replacement_index
{
public:
    using units = std::map<std::string, std::size_t, std::less<>>;

    replacement_index() = default;

    void replace(const std::string &unit, std::size_t precedence)
    {
        std::size_t &held = m_replaced[unit];
        held              = std::max(held, precedence);
    }

    // False when something of a higher precedence replaced a unit that encloses the path. A unit ends right before a separator
    // or an ordinal bracket, so the unit of a leaf list covers its ordinals.
    bool admits(std::string_view path, std::size_t precedence) const
    {
        for(std::size_t end = 1; end <= path.size(); ++end)
        {
            if(end < path.size() && path[end] != key_path::separator && path[end] != '[')
                continue;
            const auto replaced = m_replaced.find(path.substr(0, end));
            if(replaced != m_replaced.end() && replaced->second > precedence)
                return false;
        }
        return true;
    }

    const units &all() const { return m_replaced; }

private:
    units m_replaced;
};

}

#endif
