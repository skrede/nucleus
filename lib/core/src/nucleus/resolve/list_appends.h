#ifndef HPP_GUARD_NUCLEUS_RESOLVE_LIST_APPENDS_H
#define HPP_GUARD_NUCLEUS_RESOLVE_LIST_APPENDS_H

#include "nucleus/resolve/given_lists.h"
#include "nucleus/resolve/ordinal_patch.h"
#include "nucleus/resolve/leaf_list_forms.h"

#include "nucleus/error.h"

#include "nucleus/keyspace/key_path.h"

#include <map>
#include <set>
#include <string>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>
#include <algorithm>
#include <string_view>

namespace nucleus {

// Counts the elements that one layer gives a list, so that an override without an ordinal goes behind them. In a container that closes
// up, two spellings of an ordinal name one instance by two numbers, so which list is meant is known only once the instance is located.
class list_appends
{
    // `next` is the ordinal of the next element without one.
    struct written_forms
    {
        written_forms()
                : indexed()
                , plain()
                , next(0)
        {
        }

        std::string   indexed;
        std::string   plain;
        std::uint64_t next;
    };

public:
    list_appends(given_lists &lists, const overridden_content &content)
            : m_lists(lists)
            , m_content(content)
            , m_forms()
            , m_refusal()
    {
    }

    // The path of what the override gives, noted among the given lists if it is an element. Nothing where the layer gives the list in
    // the other form. `counted` is the precedence that the override counts at, `own` the one that it is written with.
    std::optional<std::string> target(const ordinal_patch &patch, const std::string &path, std::size_t counted, std::size_t own)
    {
        // No override gives a container a value, so a path that ends in an ordinal is the element of a list.
        if(!patch.appended && !path.ends_with(']'))
            return path;
        const std::string list  = patch.appended ? path : path.substr(0, path.rfind('['));
        written_forms    &forms = m_forms[{list, counted}];
        if(patch.appended && forms.plain.empty())
            forms.next = opened(list, counted, own);
        (patch.appended ? forms.plain : forms.indexed) = patch.spelled();
        if(refuse_both(forms, patch.prov.layer, list))
            return std::nullopt;
        const std::uint64_t ordinal = patch.appended ? forms.next++ : key_path::ordinal_of(std::string_view(path).substr(list.size()));
        m_lists.give(list, counted, {ordinal});
        return element(list, ordinal);
    }

    void note_indexed(const std::string &list, std::size_t precedence, std::uint64_t ordinal) { m_forms[{list, precedence}].indexed = element(list, ordinal); }

    // The first list that a layer gives in two forms.
    const std::optional<error> &refusal() const { return m_refusal; }

private:
    given_lists                                                 &m_lists;
    const overridden_content                                    &m_content;
    std::map<std::pair<std::string, std::size_t>, written_forms> m_forms;
    std::optional<error>                                         m_refusal;

    static std::string element(const std::string &list, std::uint64_t ordinal) { return list + "[" + std::to_string(ordinal) + "]"; }

    static std::uint64_t behind(const std::set<std::uint64_t> &ordinals) { return ordinals.empty() ? 0 : *ordinals.rbegin() + 1; }

    // What an element merged by key holds of the list is found only in the content. Entries without ordinals leave no gap there.
    std::uint64_t opened(const std::string &list, std::size_t counted, std::size_t own)
    {
        const std::string prefix = list + "[";
        for(auto at = m_content.origins.all().lower_bound(prefix); at != m_content.origins.all().end() && at->first.starts_with(prefix); ++at)
            if(const std::size_t held = m_content.precedence_at(at->first, at->second); held == counted || held == own)
                m_lists.give(list, held, {key_path::ordinal_of(std::string_view(at->first).substr(list.size()))});
        const std::set<std::uint64_t> &given = m_lists.given(list, counted);
        if(!given.empty() && !gives_whole_list(given))
            note_indexed(list, counted, *given.begin());
        return first_free(list, counted, own);
    }

    // A list that the instance gives whole replaces the inherited one, and so does an instance around it that it gives.
    std::uint64_t first_free(const std::string &list, std::size_t counted, std::size_t own)
    {
        if(const std::set<std::uint64_t> &held = m_lists.given(list, own); gives_whole_list(held))
            return behind(held);
        return m_content.replaced.admits(list, counted) ? behind(m_lists.given(list, counted)) : 0;
    }

    bool refuse_both(const written_forms &forms, const std::string &layer, const std::string &list)
    {
        if(forms.indexed.empty() || forms.plain.empty())
            return false;
        if(!m_refusal)
            m_refusal = leaf_list_forms::given_in_two(layer, forms.indexed, forms.plain, list);
        return true;
    }
};

}

#endif
