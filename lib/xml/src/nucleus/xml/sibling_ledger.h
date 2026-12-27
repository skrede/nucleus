#ifndef HPP_GUARD_NUCLEUS_XML_SIBLING_LEDGER_H
#define HPP_GUARD_NUCLEUS_XML_SIBLING_LEDGER_H

#include <map>
#include <cstddef>
#include <optional>
#include <string_view>

namespace nucleus::xml {

// The names that one element gives, by its attributes and by its children. A name is kept as a view, so it has to come from the
// document, which outlives the walk.
class sibling_ledger
{
    struct first_place
    {
        std::size_t offset;
        // Unknown until a child gives the name again.
        std::optional<bool> repeats;
    };

public:
    sibling_ledger()
            : m_given()
    {
    }

    // The offset of the first occurrence when the name clashes with it, as for `admit_child`.
    std::optional<std::size_t> admit_attribute(std::string_view name, std::size_t offset)
    {
        const auto [at, fresh] = m_given.try_emplace(name, first_place{offset, false});
        return fresh ? std::nullopt : std::optional(at->second.offset);
    }

    // An attribute that directs the reader holds no key, so a child may have its name.
    void release(std::string_view name) { m_given.erase(name); }

    // `repeats` is asked at most once for a name. An attribute never repeats, even where the schema repeats the element.
    template<typename Repeats>
    std::optional<std::size_t> admit_child(std::string_view name, std::size_t offset, Repeats repeats)
    {
        const auto [at, fresh] = m_given.try_emplace(name, first_place{offset, std::nullopt});
        if(fresh)
            return std::nullopt;
        first_place &first = at->second;
        if(!first.repeats)
            first.repeats = repeats();
        return *first.repeats ? std::nullopt : std::optional(first.offset);
    }

private:
    std::map<std::string_view, first_place> m_given;
};

}

#endif
