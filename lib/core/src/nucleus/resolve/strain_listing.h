#ifndef HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_LISTING_H
#define HPP_GUARD_NUCLEUS_RESOLVE_STRAIN_LISTING_H

#include "nucleus/resolve/strain_ledger.h"

#include "nucleus/detail/message_format.h"

#include <map>
#include <string>
#include <vector>

namespace nucleus {

inline std::string quoted_list(const std::vector<std::string> &values)
{
    std::string listed;
    for(const std::string &v : values)
    {
        if(!listed.empty())
            listed += ", ";
        listed += detail::message("'{}'", v);
    }
    return listed;
}

inline std::string strain_values(const std::map<std::string, strain_ledger::introduction> &strains)
{
    std::vector<std::string> values;
    values.reserve(strains.size());
    for(const auto &[key_value, _] : strains)
        values.push_back(key_value);
    return quoted_list(values);
}

}

#endif
