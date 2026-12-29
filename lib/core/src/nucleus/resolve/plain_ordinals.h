#ifndef HPP_GUARD_NUCLEUS_RESOLVE_PLAIN_ORDINALS_H
#define HPP_GUARD_NUCLEUS_RESOLVE_PLAIN_ORDINALS_H

#include "nucleus/resolve/resolve_types.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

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

// Puts each plain ordinal of a path in brackets: node/0/port becomes node[0]/port.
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
            const keyspace_entry &entry, const layered_handle &layer) const
    {
        bracketed_path result{{}, {}, {}, {}};
        for(const std::string &segment : path.segments())
        {
            if(!counts(result, segment, repeated))
            {
                result.segments.push_back(segment);
                continue;
            }
            const auto ordinal = ordinal_of(segment, entry, layer);
            if(!ordinal)
                return unexpected(ordinal.error());
            result.ordinal   = ordinal.value();
            result.container = key_path{result.segments}.str();
            result.plain.push_back(result.segments.size() - 1);
            result.segments.back() += "[" + std::to_string(ordinal.value()) + "]";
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

    static expected<std::uint64_t, resolve_fold_error>
    ordinal_of(std::string_view segment, const keyspace_entry &entry, const layered_handle &layer)
    {
        auto ordinal = key_path::ordinal_in_domain(segment);
        if(!ordinal)
            return unexpected(error{errc::malformed_source, nucleus::format("source '{}': malformed key path '{}': CLI ordinal segment "
                                                                            "'{}' is above the maximum ordinal {}",
                                                                            layer.label, entry.path, segment, key_path::max_ordinal)});
        if(segment.size() > 1 && segment.starts_with('0'))
            return unexpected(error{errc::malformed_source, nucleus::format("source '{}': malformed key path '{}': CLI ordinal segment "
                                                                            "'{}' has a leading zero",
                                                                            layer.label, entry.path, segment)});
        return *ordinal;
    }
};

}

#endif
