#ifndef HPP_GUARD_NUCLEUS_RESOLVE_WRITTEN_ORDINALS_H
#define HPP_GUARD_NUCLEUS_RESOLVE_WRITTEN_ORDINALS_H

#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/provenance.h"
#include "nucleus/keyspace/canonical_path.h"

#include <map>
#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <optional>
#include <algorithm>
#include <string_view>

namespace nucleus {

// Where the path of an override leads. If the instance of a plain ordinal is missing, `path` ends in what a higher layer may have
// replaced instead, and `counted` tells how many instances stand beside the one that the last plain ordinal names.
struct written_target
{
    std::string path;
    bool        exists;
    std::size_t counted;
};

// Finds the instance that an override means before the ordinals close up: a plain ordinal counts the instances as they load, a
// bracketed one is taken as the layers wrote it. The two differ only in a collection that closes up.
class written_ordinals
{
public:
    written_ordinals(const provenance &origins, const std::set<std::string> &closing)
            : m_origins(origins)
            , m_closing(closing)
            , m_added()
            , m_present()
    {
    }

    // `plain` holds the positions of the segments whose ordinal was plain, ascending.
    written_target locate(const key_path &spelled, const std::vector<std::size_t> &plain)
    {
        std::string path;
        for(std::size_t i = 0; i < spelled.size(); ++i)
        {
            const std::string &segment = spelled.segments()[i];
            if(!std::ranges::binary_search(plain, i))
            {
                path = extended_path(path, segment);
                continue;
            }
            const std::string collection = extended_path(path, key_path::base_name(segment));
            const auto        written    = written_at(collection, key_path::ordinal_of(segment));
            if(!written)
                return {missing(collection, spelled, i), false, i == plain.back() ? present(collection).size() : 0};
            path = collection + "[" + std::to_string(*written) + "]";
        }
        return {std::move(path), true, 0};
    }

    // Notes the instances that an override adds behind its last plain ordinal. They count only in a collection that no `locate` has
    // read yet, so the overrides are located in the order of the depth of their last plain ordinal.
    void add(const key_path &target, std::size_t last_plain)
    {
        std::string prefix;
        for(std::size_t i = 0; i < target.size(); ++i)
        {
            const std::string &segment = target.segments()[i];
            if(i > last_plain && key_path::is_indexed_segment(segment))
                m_added[extended_path(prefix, key_path::base_name(segment))].insert(key_path::ordinal_of(segment));
            prefix = extended_path(prefix, segment);
        }
    }

private:
    const provenance                                 &m_origins;
    const std::set<std::string>                      &m_closing;
    std::map<std::string, std::set<std::uint64_t>>    m_added;
    std::map<std::string, std::vector<std::uint64_t>> m_present;

    bool closes(std::string_view collection) const
    {
        std::string declared;
        for(std::size_t at = 0; at < collection.size();)
        {
            const std::size_t open = std::min(collection.find('[', at), collection.size());
            declared.append(collection, at, open - at);
            at = std::min(collection.find(']', open), collection.size() - 1) + 1;
        }
        return m_closing.contains(declared);
    }

    // The ordinals in use, ascending.
    const std::vector<std::uint64_t> &present(const std::string &collection)
    {
        const auto [at, first] = m_present.try_emplace(collection);
        if(!first)
            return at->second;
        std::set<std::uint64_t> ordinals = m_added[collection];
        const std::string       prefix   = collection + "[";
        for(auto each = m_origins.all().lower_bound(prefix); each != m_origins.all().end() && each->first.starts_with(prefix); ++each)
            if(const auto ordinal = key_path::ordinal_in_domain(std::string_view(each->first).substr(prefix.size(), each->first.find(']', prefix.size()) - prefix.size())))
                ordinals.insert(*ordinal);
        at->second.assign(ordinals.begin(), ordinals.end());
        return at->second;
    }

    std::optional<std::uint64_t> written_at(const std::string &collection, std::uint64_t ordinal)
    {
        const std::vector<std::uint64_t> &ordinals = present(collection);
        if(closes(collection))
            return ordinal < ordinals.size() ? std::optional(ordinals[static_cast<std::size_t>(ordinal)]) : std::nullopt;
        return std::ranges::binary_search(ordinals, ordinal) ? std::optional(ordinal) : std::nullopt;
    }

    // Where the ordinals close up, one past the last names nothing that a layer wrote, so only what encloses it can be replaced.
    std::string missing(const std::string &collection, const key_path &spelled, std::size_t at) const
    {
        if(closes(collection))
            return collection;
        std::string path = collection.substr(0, collection.rfind(key_path::separator));
        for(std::size_t i = at; i < spelled.size(); ++i)
            path = extended_path(path, spelled.segments()[i]);
        return path;
    }
};

}

#endif
