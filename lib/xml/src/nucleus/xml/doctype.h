#ifndef HPP_GUARD_NUCLEUS_XML_DOCTYPE_H
#define HPP_GUARD_NUCLEUS_XML_DOCTYPE_H

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>

namespace nucleus::xml {

struct delimiter_pair
{
    std::string_view start;
    std::string_view end;
};

// What stands in a comment, a processing instruction or a literal is no markup of the DOCTYPE.
inline constexpr std::array<delimiter_pair, 4> opaque_parts{{{"<!--", "-->"}, {"<?", "?>"}, {"\"", "\""}, {"'", "'"}}};

// `text` is not empty. A part that never ends takes the rest of the text.
inline std::size_t length_of_part(std::string_view text)
{
    for(const delimiter_pair &part : opaque_parts)
    {
        if(!text.starts_with(part.start))
            continue;
        const std::size_t end = text.find(part.end, part.start.size());
        return end == std::string_view::npos ? text.size() : end + part.end.size();
    }
    return 1;
}

// XML 1.0, AttlistDecl: https://www.w3.org/TR/xml/#NT-AttlistDecl
inline std::optional<std::size_t> attribute_list_declaration(std::string_view doctype)
{
    for(std::size_t offset = 0; offset < doctype.size(); offset += length_of_part(doctype.substr(offset)))
        if(doctype.substr(offset).starts_with("<!ATTLIST"))
            return offset;
    return std::nullopt;
}

}

#endif
