#ifndef HPP_GUARD_NUCLEUS_XML_GIVEN_PLACES_H
#define HPP_GUARD_NUCLEUS_XML_GIVEN_PLACES_H

#include <map>
#include <string>
#include <cstddef>
#include <utility>
#include <optional>

namespace nucleus::xml {

// The paths that one document gives, each with the place that gives it first.
class given_places
{
public:
    given_places()
            : m_first()
    {
    }

    // The offset of the first place when the path was given before.
    std::optional<std::size_t> admit(std::string path, std::size_t offset)
    {
        const auto [at, fresh] = m_first.try_emplace(std::move(path), offset);
        return fresh ? std::nullopt : std::optional(at->second);
    }

private:
    std::map<std::string, std::size_t> m_first;
};

}

#endif
