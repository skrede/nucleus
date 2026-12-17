#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_MECHANISM_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_MECHANISM_H

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"

#include <span>
#include <string>
#include <vector>
#include <cstddef>
#include <string_view>

namespace nucleus::feature_matrix {

// One known defect: the cells it reaches, the stage it stops them at, and a text that its reason always contains.
struct mechanism
{
    bool (*reaches)(const cell &);
    outcome          result;
    std::string_view reason;
};

// Several defects can reach one cell. The one that shows is the first in the table.
using mechanism_table = std::span<const mechanism>;

inline std::size_t shown_in(mechanism_table table, const cell &at)
{
    std::size_t index = 0;
    while(index < table.size() && !table[index].reaches(at))
        ++index;
    return index;
}

inline bool listed_in(mechanism_table table, const cell &at)
{
    return shown_in(table, at) < table.size();
}

inline verdict expected_verdict(mechanism_table table, const cell &at)
{
    const std::size_t index = shown_in(table, at);
    return index == table.size() ? holds() : verdict{table[index].result, std::string(table[index].reason)};
}

inline std::vector<std::size_t> cells_per_mechanism(mechanism_table table, const std::vector<cell> &listed)
{
    std::vector<std::size_t> counts(table.size());
    for(const cell &at : listed)
        ++counts.at(shown_in(table, at));
    return counts;
}

}

#endif
