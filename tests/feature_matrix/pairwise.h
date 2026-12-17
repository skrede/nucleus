#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_PAIRWISE_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_PAIRWISE_H

#include "feature_matrix/axes.h"

#include <bitset>
#include <vector>
#include <cstddef>
#include <algorithm>

namespace nucleus::feature_matrix {

inline constexpr std::size_t digit_count = 23;

using pair_set = std::bitset<digit_count * digit_count>;

inline pair_set pairs_of(const cell &at)
{
    pair_set          pairs;
    const cell_digits digits = digits_of(at);
    std::size_t       row    = 0;
    for(std::size_t first = 0; first < digits.size(); row += extents[first++])
    {
        std::size_t column = row + extents[first];
        for(std::size_t second = first + 1; second < digits.size(); column += extents[second++])
            pairs.set((row + digits[first]) * digit_count + column + digits[second]);
    }
    return pairs;
}

// Greedy covering array. max_element returns the first of equal cells, so every platform picks the same set.
// What is already picked stays, and only the pairs it leaves open are covered.
inline std::vector<cell> pairwise_cells(const std::vector<cell> &candidates, std::vector<cell> picked = {})
{
    pair_set uncovered;
    for(const cell &at : candidates)
        uncovered |= pairs_of(at);
    for(const cell &at : picked)
        uncovered &= ~pairs_of(at);
    while(uncovered.any())
    {
        const auto gain = [&uncovered](const cell &at)
        { return (pairs_of(at) & uncovered).count(); };
        picked.push_back(*std::ranges::max_element(candidates, {}, gain));
        uncovered &= ~pairs_of(picked.back());
    }
    return picked;
}

}

#endif
