#ifndef HPP_GUARD_NUCLEUS_RESOLVE_PLAIN_ORDINALS_H
#define HPP_GUARD_NUCLEUS_RESOLVE_PLAIN_ORDINALS_H

#include "nucleus/resolve/resolve_types.h"

#include "nucleus/error.h"
#include "nucleus/expected.h"

#include "nucleus/detail/message_format.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/key_path.h"

#include "nucleus/schema/schema_registry.h"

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

// Puts each plain ordinal of a path in brackets: node/0/port becomes node[0]/port. An ordinal among the first `anchored` segments,
// which a source's anchor gives, counts as a plain one however it is spelled.
class plain_ordinals
{
public:
    // `plain` holds the positions of the segments whose ordinal was plain, ascending. `ordinal` is the last of these, and `container`
    // the path that it counts in.
    struct bracketed_path
    {
        std::vector<std::size_t>     plain;
        std::vector<std::string>     segments;
        std::optional<std::uint64_t> ordinal;
        std::string                  container;
    };

    explicit plain_ordinals(const schema_registry &schema)
            : m_schema(schema)
    {
    }

    static bool any(const key_path &path) { return std::ranges::any_of(path.segments(), decimal); }

    expected<bracketed_path, resolve_fold_error> bracketed(
            const key_path &path, const std::set<std::string> &repeated,
            const keyspace_entry &entry, const layered_handle &layer, std::size_t anchored = 0) const
    {
        bracketed_path result{{}, {}, {}, {}};
        for(std::size_t i = 0; i < path.size(); ++i)
        {
            const std::string &segment = path.segments()[i];
            if(!counts(result, segment, repeated))
            {
                result.segments.push_back(segment);
                if(i < anchored && names_repeated(result, repeated))
                    note(result, key_path::ordinal_of(segment));
                continue;
            }
            const auto ordinal = ordinal_of(segment, entry, layer);
            if(!ordinal)
                return unexpected(ordinal.error());
            result.segments.back() += "[" + std::to_string(ordinal.value()) + "]";
            note(result, ordinal.value());
        }
        return result;
    }

private:
    const schema_registry &m_schema;

    static bool decimal(std::string_view segment)
    {
        return !segment.empty() && std::ranges::all_of(segment, [](char c)
                                                       { return c >= '0' && c <= '9'; });
    }

    // A container has one ordinal: `node[0][1]` is no valid path, and the schema would read it as the key of an instance.
    bool counts(const bracketed_path &before, const std::string &segment, const std::set<std::string> &repeated) const
    {
        if(!decimal(segment) || before.segments.empty() || key_path::is_indexed_segment(before.segments.back()))
            return false;
        return repeated.contains(m_schema.canonical_text(key_path{before.segments}));
    }

    // The container with the primary key is no repeated one, so its ordinal stays a bracketed one: it has no plain form.
    bool names_repeated(const bracketed_path &path, const std::set<std::string> &repeated) const
    {
        return key_path::is_indexed_segment(path.segments.back()) && repeated.contains(m_schema.canonical_text(key_path{path.segments}));
    }

    static void note(bracketed_path &path, std::uint64_t ordinal)
    {
        const std::string instance = key_path{path.segments}.str();
        path.ordinal               = ordinal;
        path.container             = instance.substr(0, instance.rfind('['));
        path.plain.push_back(path.segments.size() - 1);
    }

    static expected<std::uint64_t, resolve_fold_error>
    ordinal_of(std::string_view segment, const keyspace_entry &entry, const layered_handle &layer)
    {
        auto ordinal = key_path::ordinal_in_domain(segment);
        if(!ordinal)
            return unexpected(error{errc::malformed_source, detail::message("source '{}': malformed key path '{}': CLI ordinal segment "
                                                                            "'{}' is above the maximum ordinal {}",
                                                                            layer.label, entry.path, segment, key_path::max_ordinal)});
        if(segment.size() > 1 && segment.starts_with('0'))
            return unexpected(error{errc::malformed_source, detail::message("source '{}': malformed key path '{}': CLI ordinal segment "
                                                                            "'{}' has a leading zero",
                                                                            layer.label, entry.path, segment)});
        return *ordinal;
    }
};

}

#endif
