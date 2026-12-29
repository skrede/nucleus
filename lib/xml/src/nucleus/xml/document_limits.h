#ifndef HPP_GUARD_NUCLEUS_XML_DOCUMENT_LIMITS_H
#define HPP_GUARD_NUCLEUS_XML_DOCUMENT_LIMITS_H

#include "text_position.h"

#include <cstddef>
#include <algorithm>
#include <string_view>

namespace nucleus::xml {

// The walk recurses once for each level, so without a cap the document would choose the depth of the stack.
inline constexpr std::size_t max_element_depth = 64;

// Each entry holds its whole path, so without a cap a long name would take memory that grows with the square of the document.
inline constexpr std::size_t max_path_length = 4096;

inline bool exceeds_path_length(std::string_view path)
{
    if(path.size() <= max_path_length)
        return false;
    const auto continuing = static_cast<std::size_t>(std::ranges::count_if(path, continues_character));
    return path.size() - continuing > max_path_length;
}

}

#endif
