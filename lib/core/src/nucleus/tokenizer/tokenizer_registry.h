#ifndef HPP_GUARD_NUCLEUS_TOKENIZER_TOKENIZER_REGISTRY_H
#define HPP_GUARD_NUCLEUS_TOKENIZER_TOKENIZER_REGISTRY_H

#include "nucleus/tokenizer/tokenizer.h"

#include "nucleus/identity.h"

#include "nucleus/registry/registration.h"

#include <ranges>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <string_view>

namespace nucleus {

// One of the three flat sibling registries. Holds NO reference/pointer/handle to
// any other registry; siblings are passed as parameters via the transient
// resolution context, never stored. See schema_registry for the invariant note.
//
// It stores built tokenizers (each an immutable category -> field/function
// surface) tagged with the opaque owner token, and answers a category lookup so
// the resolver can dispatch ${category....} against the matching tokenizer.
class tokenizer_registry
{
public:
    tokenizer_registry() = default;

    void add(tokenizer tok, owner_token owner)
    {
        m_entries.push_back(make_registration(std::move(tok), std::move(owner)));
    }

    // Only for the tokenizers of the engine, so that one of the host is never shadowed and can be told apart.
    void add_engine_built(tokenizer tok, owner_token owner)
    {
        m_engine_built.push_back(make_registration(std::move(tok), std::move(owner)));
    }

    std::size_t size() const { return m_entries.size() + m_engine_built.size(); }

    // Returns the tokenizer registered for `category`, or nullptr. Last
    // registration wins on a duplicate category, so a host override shadows an
    // earlier built-in for the same category name.
    const tokenizer *find(std::string_view category) const
    {
        for(const auto &entry : std::views::reverse(m_entries))
            if(entry.spec.category() == category)
                return &entry.spec;
        return find_engine_built(category);
    }

    bool engine_answers(std::string_view category) const
    {
        const tokenizer *built = find_engine_built(category);
        return built != nullptr && built == find(category);
    }

private:
    std::vector<registration<tokenizer>> m_entries;
    std::vector<registration<tokenizer>> m_engine_built;

    const tokenizer *find_engine_built(std::string_view category) const
    {
        for(const auto &entry : m_engine_built)
            if(entry.spec.category() == category)
                return &entry.spec;
        return nullptr;
    }
};

}

#endif
