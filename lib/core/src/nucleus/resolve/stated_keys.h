#ifndef HPP_GUARD_NUCLEUS_RESOLVE_STATED_KEYS_H
#define HPP_GUARD_NUCLEUS_RESOLVE_STATED_KEYS_H

#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/displaced_values.h"
#include "nucleus/resolve/strain_scope_bounds.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"

#include "nucleus/utility/display_controls.h"

#include <map>
#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <algorithm>
#include <string_view>

namespace nucleus {

inline error read_only_identity(const std::string &path, std::size_t rank)
{
    return error{errc::layering_violation, nucleus::format("identity field '{}' is read-only; source at rank {} cannot override it", path, rank)};
}

inline std::string disagreeing_key(const std::string &text, const std::string &written, const std::string &instance)
{
    return nucleus::format("primary-key value '{}' at '{}' disagrees with the instance '{}' it is written in", detail::displayed_text(text), detail::displayed_text(written),
                           detail::displayed_text(instance));
}

inline bool holds_reference(std::string_view text) { return text.find("${") != std::string_view::npos; }

struct stated_key
{
    std::string text;
    std::size_t rank;
    bool        chain;
    bool        admitted;
};

// What content that names no instance gives the key field. A layer that names one instance there gives the others nothing, and one
// that names another than the selected one is refused.
class stated_keys
{
public:
    stated_keys(const keyspace &building, const provenance &prov, const displaced_values &displaced, const key_path &identity)
            : m_chosen()
            , m_identity(identity.str())
            , m_stated()
            , m_others()
    {
        for(const displaced_value &each : displaced.all())
            if(each.path == identity)
                note(each.val, each.prov);
        if(const value *stored = building.find(identity))
            note(*stored, *prov.of(m_identity));
    }

    // The load succeeds only if every key that the scope of the chosen instance admits names that instance, so a reference among them
    // names no other one whatever it resolves to.
    void select(const std::string &chosen, const strain_scope_bounds &scope)
    {
        m_chosen = chosen;
        for(stated_key &each : m_stated)
            each.admitted = scope_admits_unnamed(scope, each.rank, each.chain);
    }

    // Whether only resolved references can tell if a layer that the chosen instance does not admit names this one.
    bool any_undecided(const std::string &key) const
    {
        return std::ranges::any_of(m_stated, [&key](const stated_key &each)
                                   { return !each.admitted && open_between(each, key); });
    }

    std::vector<stated_key> undecided(const std::string &key, const strain_scope_bounds &scope) const
    {
        std::vector<stated_key> open;
        for(const stated_key &each : m_stated)
            if(!each.admitted && open_between(each, key) && scope_admits_unnamed(scope, each.rank, each.chain))
                open.push_back(each);
        return open;
    }

    // The undecided layers that turned out not to name the instance.
    void decide(const std::string &key, std::set<std::size_t> others) { m_others[key] = std::move(others); }

    std::set<std::size_t> foreign_ranks(const std::string &key) const
    {
        const auto            decided = m_others.find(key);
        std::set<std::size_t> ranks   = decided != m_others.end() ? decided->second : std::set<std::size_t>{};
        for(const stated_key &each : m_stated)
            if(names_another(each, key) || (each.admitted && key != m_chosen && open_between(each, key)))
                ranks.insert(each.rank);
        return ranks;
    }

    expected<void, resolve_fold_error> require_selected(const std::string &key, const strain_scope_bounds &scope) const
    {
        for(const stated_key &each : m_stated)
            if(names_another(each, key) && scope_admits_unnamed(scope, each.rank, each.chain))
                return unexpected(read_only_identity(m_identity, each.rank));
        return {};
    }

    // Those that name the instance or another one only once references are resolved. One that a higher layer replaces is among them.
    std::vector<stated_key> open_keys(const std::string &key, const strain_scope_bounds &scope) const
    {
        std::vector<stated_key> open;
        for(const stated_key &each : m_stated)
            if(each.text != key && open_between(each, key) && scope_admits_unnamed(scope, each.rank, each.chain))
                open.push_back(each);
        return open;
    }

private:
    std::string                                  m_chosen;
    std::string                                  m_identity;
    std::vector<stated_key>                      m_stated;
    std::map<std::string, std::set<std::size_t>> m_others;

    // Noted in fold order, and the last write of a layer is the one it gives.
    void note(const value &val, const origin &prov)
    {
        if(!m_stated.empty() && m_stated.back().rank == prov.rank)
            m_stated.pop_back();
        m_stated.push_back({std::string(val.text()), prov.rank, prov.inheritance_layer.has_value(), false});
    }

    // A reference is compared once it has resolved. A key can hold one too, as the text that a document gave for the name.
    static bool open_between(const stated_key &each, const std::string &key) { return holds_reference(each.text) || holds_reference(key); }

    static bool names_another(const stated_key &each, const std::string &key) { return each.text != key && !open_between(each, key); }
};

}

#endif
