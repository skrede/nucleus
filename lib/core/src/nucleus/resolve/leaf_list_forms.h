#ifndef HPP_GUARD_NUCLEUS_RESOLVE_LEAF_LIST_FORMS_H
#define HPP_GUARD_NUCLEUS_RESOLVE_LEAF_LIST_FORMS_H

#include "nucleus/resolve/resolve_types.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/key_path.h"

#include <map>
#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <iterator>
#include <algorithm>
#include <string_view>

namespace nucleus {

// A layer gives a leaf list with explicit ordinals or as plain entries. Both are stored at the same paths, so the form is known only
// while the layer arrives. Ordinals may leave a gap, so the lists that any layer wrote with them are kept.
class leaf_list_forms
{
    struct written_form
    {
        bool                    indexed;
        std::string_view        first_path;
        std::set<std::uint64_t> stored;
    };

public:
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
        return unexpected(error{errc::layering_violation, nucleus::format("source '{}': entries '{}' and '{}' address repeated field '{}' in two forms; "
                                                                          "one layer uses one form for a list: explicit ordinals or plain entries",
                                                                          label, at->second.first_path, entry.path, at->first)});
    }

    // The lists that the open layer stored with ordinals from zero and without a gap.
    std::vector<std::string> given_whole() const
    {
        std::vector<std::string> lists;
        for(const auto &[list, form] : m_forms)
            if(!form.stored.empty() && form.stored.size() == *form.stored.rbegin() + 1)
                lists.push_back(list);
        return lists;
    }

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
