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

#include <set>
#include <string>
#include <vector>
#include <cstddef>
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
};

// What content that names no instance gives the key field. A layer that names one instance there gives the others nothing, and one
// that names another than the selected one is refused.
class stated_keys
{
public:
    stated_keys(const keyspace &building, const provenance &prov, const displaced_values &displaced, const key_path &identity)
            : m_identity(identity.str())
    {
        for(const displaced_value &each : displaced.all())
            if(each.path == identity)
                note(each.val, each.prov);
        if(const value *stored = building.find(identity))
            note(*stored, *prov.of(m_identity));
    }

    std::set<std::size_t> foreign_ranks(const std::string &key) const
    {
        std::set<std::size_t> ranks;
        for(const stated_key &each : m_stated)
            if(names_another(each, key))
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
            if(each.text != key && (holds_reference(each.text) || holds_reference(key)) && scope_admits_unnamed(scope, each.rank, each.chain))
                open.push_back(each);
        return open;
    }

private:
    std::string             m_identity;
    std::vector<stated_key> m_stated;

    // Noted in fold order, and the last write of a layer is the one it gives.
    void note(const value &val, const origin &prov)
    {
        if(!m_stated.empty() && m_stated.back().rank == prov.rank)
            m_stated.pop_back();
        m_stated.push_back({std::string(val.text()), prov.rank, prov.inheritance_layer.has_value()});
    }

    // A reference is compared once it has resolved. A key can hold one too, as the text that a document gave for the name.
    static bool names_another(const stated_key &each, const std::string &key) { return each.text != key && !holds_reference(each.text) && !holds_reference(key); }
};

}

#endif
