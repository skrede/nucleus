#ifndef HPP_GUARD_NUCLEUS_RESOLVE_LEAF_LIST_FORMS_H
#define HPP_GUARD_NUCLEUS_RESOLVE_LEAF_LIST_FORMS_H

#include "nucleus/resolve/resolve_types.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"

#include "nucleus/detail/message_format.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/key_path.h"

#include <map>
#include <set>
#include <string>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <iterator>
#include <algorithm>
#include <string_view>

namespace nucleus {

// Whether the ordinals run from zero without a gap.
inline bool gives_whole_list(const std::set<std::uint64_t> &ordinals) { return !ordinals.empty() && ordinals.size() == *ordinals.rbegin() + 1; }

// A layer gives a leaf list with explicit ordinals or as plain entries. Both are stored at the same paths, so the form is known only
// while the layer arrives. Ordinals may leave a gap, so the lists that any layer wrote with them are kept.
class leaf_list_forms
{
public:
    struct written_form
    {
        bool                    indexed;
        std::string_view        first_path;
        std::set<std::uint64_t> stored;
    };

    leaf_list_forms() = default;

    void declare(const std::set<std::string> &repeated, const std::set<std::string> &containers)
    {
        m_leaves.clear();
        std::ranges::set_difference(repeated, containers, std::inserter(m_leaves, m_leaves.end()));
    }

    // Drops the noted paths, which are views into the batch of the layer before.
    void open_layer() { m_forms.clear(); }

    bool declares(const std::string &declared) const { return m_leaves.contains(declared); }

    // `path` names every instance around the list by its ordinal or key. A path that is no repeated leaf has no form.
    expected<void, resolve_fold_error> note(const std::string &path, const std::string &declared, const keyspace_entry &entry, const std::string &label, bool stored = true)
    {
        if(!declares(declared))
            return {};
        const bool  indexed = path.ends_with(']');
        std::string list    = path.substr(0, indexed ? path.rfind('[') : std::string::npos);
        if(indexed)
        {
            m_indexed_lists.insert(list);
            m_indexed_leaves.insert(declared);
        }
        const auto [at, first] = m_forms.try_emplace(std::move(list), written_form{indexed, entry.path, {}});
        if(indexed && stored)
            at->second.stored.insert(key_path::ordinal_of(std::string_view(path).substr(path.rfind(key_path::separator) + 1)));
        if(first || at->second.indexed == indexed)
            return {};
        return unexpected(given_in_two(label, at->second.first_path, entry.path, at->first));
    }

    static error given_in_two(std::string_view label, std::string_view one, std::string_view other, std::string_view list)
    {
        return error{errc::layering_violation, detail::message("source '{}': entries '{}' and '{}' address repeated field '{}' in two forms; "
                                                               "one layer uses one form for a list: explicit ordinals or plain entries",
                                                               label, one, other, list)};
    }

    // What the open layer gives of each list, by its path without an ordinal.
    const std::map<std::string, written_form> &forms() const { return m_forms; }

    // Each list that some layer wrote with ordinals, by its path without them.
    const std::set<std::string> &indexed_lists() const { return m_indexed_lists; }

    // The declared paths of those lists.
    const std::set<std::string> &indexed_leaves() const { return m_indexed_leaves; }

private:
    std::set<std::string>               m_leaves;
    std::set<std::string>               m_indexed_lists;
    std::set<std::string>               m_indexed_leaves;
    std::map<std::string, written_form> m_forms;
};

}

#endif
