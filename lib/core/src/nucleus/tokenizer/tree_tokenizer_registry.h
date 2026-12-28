#ifndef HPP_GUARD_NUCLEUS_TOKENIZER_TREE_TOKENIZER_REGISTRY_H
#define HPP_GUARD_NUCLEUS_TOKENIZER_TREE_TOKENIZER_REGISTRY_H

#include "nucleus/tokenizer/tree_tokenizer.h"

#include "nucleus/format.h"
#include "nucleus/identity.h"

#include "nucleus/registry/registration.h"

#include <ranges>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <functional>
#include <string_view>

namespace nucleus {

// Parallel flat registry for pass-2 tree-access tokenizers. Physically separate
// from tokenizer_registry to enforce the pass-1/pass-2 dispatch boundary: entries
// here are never reachable from the pass-1 resolver_scope. Last registration of the
// same category wins, identical to tokenizer_registry::find.
class tree_tokenizer_registry
{
public:
    tree_tokenizer_registry() = default;

    void add(tree_tokenizer tok, owner_token owner)
    {
        m_entries.push_back(make_registration(std::move(tok), std::move(owner)));
    }

    // Only for a category that the host left free, so that one of the host is never shadowed.
    void add_engine_built(tree_tokenizer tok, owner_token owner)
    {
        m_engine_built.push_back(make_registration(std::move(tok), std::move(owner)));
    }

    std::size_t size() const { return m_entries.size() + m_engine_built.size(); }

    // Returns the tokenizer registered for `category`, or nullptr. Last
    // registration wins on a duplicate category so a host override shadows an
    // earlier built-in for the same category name.
    const tree_tokenizer *find(std::string_view category) const
    {
        for(const auto &entry : std::views::reverse(m_entries))
            if(entry.spec.category() == category)
                return &entry.spec;
        for(const auto &entry : m_engine_built)
            if(entry.spec.category() == category)
                return &entry.spec;
        return nullptr;
    }

    // The same categories, except that a token of the host stands for itself, as quoted text, and its resolver is never called.
    // `reading` sees what a tokenizer of the engine is asked for before it reads the tree.
    tree_tokenizer_registry without_host_calls(const std::function<void(const tree_access &)> &reading) const
    {
        tree_tokenizer_registry standing;
        for(const auto &entry : m_engine_built)
            standing.add_engine_built(tree_tokenizer(std::string(entry.spec.category()), [spec = entry.spec, reading](const tree_access &access) -> token_result
                                                     {
                                                         reading(access);
                                                         return spec.resolve(access); }),
                                      entry.owner);
        for(const auto &entry : m_entries)
            standing.add(tree_tokenizer(std::string(entry.spec.category()), [](const tree_access &access) -> token_result
                                        { return quoted_token(access); }),
                         entry.owner);
        return standing;
    }

private:
    std::vector<registration<tree_tokenizer>> m_entries;
    std::vector<registration<tree_tokenizer>> m_engine_built;

    // No quoted run can hold both quote characters, so the token is cut into runs that each lack one; read in a row they give its exact text.
    static std::string quoted_token(const tree_access &access)
    {
        const std::string written = nucleus::format("${{{}.{}}}", access.category, access.field_name);
        std::string       quoted;
        for(std::string_view rest = written; !rest.empty();)
        {
            const std::size_t      first = rest.find_first_of("'\"");
            const char             quote = first != std::string_view::npos && rest[first] == '"' ? '\'' : '"';
            const std::string_view run   = rest.substr(0, rest.find(quote));
            quoted += nucleus::format("${{{}{}{}}}", quote, run, quote);
            rest.remove_prefix(run.size());
        }
        return quoted;
    }
};

}

#endif
