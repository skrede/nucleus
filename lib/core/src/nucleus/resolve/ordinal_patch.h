#ifndef HPP_GUARD_NUCLEUS_RESOLVE_ORDINAL_PATCH_H
#define HPP_GUARD_NUCLEUS_RESOLVE_ORDINAL_PATCH_H

#include "nucleus/error.h"

#include "nucleus/detail/message_format.h"

#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/provenance.h"
#include "nucleus/keyspace/canonical_path.h"

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <functional>

namespace nucleus {

// An argv write whose path spelled `ordinal` as a plain segment. `container` holds the instance and `path` has every ordinal in
// brackets; `plain` tells which of its segments were spelled plainly. An appended one adds to the list at `path`.
struct ordinal_patch
{
    std::uint64_t            ordinal;
    std::string              container;
    key_path                 path;
    value                    val;
    origin                   prov;
    std::vector<std::size_t> plain;
    bool                     appended;

    std::string instance() const { return container + "[" + std::to_string(ordinal) + "]"; }

    std::string spelled() const
    {
        std::vector<std::string> segments = path.segments();
        for(const std::size_t at : plain)
            segments[at] = extended_path(key_path::base_name(segments[at]), std::to_string(key_path::ordinal_of(segments[at])));
        return key_path{std::move(segments)}.str();
    }
};

inline error ordinal_out_of_range(std::uint64_t ordinal, const std::string &container, std::size_t existing)
{
    return error{errc::schema_violation, detail::message("argv ordinal {} for '{}' is out of range: {} instance(s) exist; out of range", ordinal, container, existing)};
}

using patch_references = std::vector<std::reference_wrapper<const ordinal_patch>>;

}

#endif
