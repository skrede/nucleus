#ifndef HPP_GUARD_NUCLEUS_TOKENIZER_SUBSTRING_SEARCH_H
#define HPP_GUARD_NUCLEUS_TOKENIZER_SUBSTRING_SEARCH_H

#include <vector>
#include <cstddef>

namespace nucleus {

// For every prefix of needle, the length of its longest proper prefix that is also its suffix.
template<typename text_type>
std::vector<std::size_t> border_table(text_type needle)
{
    std::vector<std::size_t> borders(needle.size(), 0);
    std::size_t              matched = 0;
    for(std::size_t i = 1; i < needle.size(); ++i)
    {
        while(matched != 0 && needle[i] != needle[matched])
            matched = borders[matched - 1];
        if(needle[i] == needle[matched])
            ++matched;
        borders[i] = matched;
    }
    return borders;
}

// Calls found with the offset of every occurrence of needle, from left to right and without overlap.
// Knuth-Morris-Pratt, because the standard gives its own searches no linear worst case.
template<typename text_type, typename found_type>
void for_each_occurrence(text_type text, text_type needle, found_type found)
{
    if(needle.empty() || needle.size() > text.size())
        return;
    std::vector<std::size_t> const borders = border_table(needle);
    std::size_t                    matched = 0;
    for(std::size_t i = 0; i != text.size(); ++i)
    {
        while(matched != 0 && text[i] != needle[matched])
            matched = borders[matched - 1];
        if(text[i] == needle[matched])
            ++matched;
        if(matched == needle.size())
        {
            found(i + 1 - matched);
            matched = 0;
        }
    }
}

}

#endif
