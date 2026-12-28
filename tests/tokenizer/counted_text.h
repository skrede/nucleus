#ifndef HPP_GUARD_NUCLEUS_TESTS_TOKENIZER_COUNTED_TEXT_H
#define HPP_GUARD_NUCLEUS_TESTS_TOKENIZER_COUNTED_TEXT_H

#include "nucleus/tokenizer/brace_scan.h"

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace nucleus::scan_cost_test {

// A std::string_view that adds every character it reads to a counter outside it.
class counted_text
{
public:
    counted_text(std::string_view text, std::uint64_t &reads)
            : m_text(text)
            , m_reads(reads)
    {
    }

    bool        empty() const { return m_text.empty(); }
    std::size_t size() const { return m_text.size(); }

    counted_text substr(std::size_t at, std::size_t count = std::string_view::npos) const
    {
        return {m_text.substr(at, count), m_reads};
    }

    char operator[](std::size_t at) const
    {
        ++m_reads;
        return m_text[at];
    }

    bool starts_with(std::string_view prefix) const
    {
        if(prefix.size() > size())
            return false;
        for(std::size_t i = 0; i != prefix.size(); ++i)
            if((*this)[i] != prefix[i])
                return false;
        return true;
    }

    std::size_t find_first_not_of(std::string_view characters) const
    {
        std::size_t const found = m_text.find_first_not_of(characters);
        m_reads += found == std::string_view::npos ? size() : found + 1;
        return found;
    }

    std::size_t find_last_not_of(std::string_view characters) const
    {
        std::size_t const found = m_text.find_last_not_of(characters);
        m_reads += found == std::string_view::npos ? size() : size() - found;
        return found;
    }

private:
    std::string_view m_text;
    std::uint64_t   &m_reads;
};

// Reads the rest of the body twice for every argument list and every operator, so its cost is quadratic.
template<typename text_type>
std::size_t previous_operator_scan(text_type body, std::size_t from = 0)
{
    while(from != std::string_view::npos)
    {
        std::size_t const op    = find_top_level(body, "??", from);
        std::size_t const paren = find_top_level(body, "(", from);
        if(paren == std::string_view::npos || op < paren)
            return op;
        from = skip_argument_list(body, paren);
    }
    return std::string_view::npos;
}

}

#endif
