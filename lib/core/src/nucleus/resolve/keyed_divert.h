#ifndef HPP_GUARD_NUCLEUS_RESOLVE_KEYED_DIVERT_H
#define HPP_GUARD_NUCLEUS_RESOLVE_KEYED_DIVERT_H

#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/keyed_flat_grouping.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/provenance.h"
#include "nucleus/keyspace/key_value_rule.h"

#include "nucleus/schema/instance_paths.h"
#include "nucleus/schema/schema_registry.h"

#include <string>
#include <vector>
#include <cstddef>
#include <utility>
#include <optional>

namespace nucleus {

// Keyed-merge leaves are parked rather than stored, because their final ordinals are not known
// until every layer has arrived.
class keyed_divert
{
public:
    keyed_divert(keyed_merge_state &keyed, const schema_registry &schema)
            : m_keyed(keyed)
            , m_schema(schema)
    {
    }

    void reset() { m_grouping.reset(); }

    // True when the leaf was parked and `value` moved out; false leaves `value` untouched.
    expected<bool, resolve_fold_error>
    divert(const key_path &path, const keyspace_entry &entry, std::string &value,
           const layered_handle &layer)
    {
        if(!m_keyed.any_declared())
            return false;
        const std::vector<std::string> &segs = path.segments();
        for(std::size_t len = 1; len <= segs.size(); ++len)
        {
            const std::optional<keyed_site> site = site_at(segs, len);
            if(!site)
                continue;
            if(auto empty = identifier_fault(*site, value))
                return unexpected(error{errc::schema_violation, nucleus::format("source '{}': entry '{}': {}", layer.label, entry.path, *empty)});
            auto ordinal = m_grouping.slot(*site, m_keyed.field_of(site->canonical), entry, layer.label);
            if(!ordinal)
                return unexpected(ordinal.error());
            m_keyed.divert(site->container, site->canonical,
                           keyed_merge_state::keyed_instance_entry{
                                   layer.rank, ordinal.value(), site->suffix, std::move(value),
                                   origin{layer.rank, layer.label, layer.owner, layer.inheritance_layer}});
            return true;
        }
        return false;
    }

private:
    keyed_merge_state     &m_keyed;
    keyed_flat_grouping    m_grouping;
    const schema_registry &m_schema;

    std::optional<keyed_site>
    site_at(const std::vector<std::string> &segs, std::size_t len) const
    {
        const auto prefix = key_path::parse(join_range(segs, 0, len));
        if(!prefix)
            return std::nullopt;
        const std::string canonical = m_schema.canonical_text(prefix.value());
        if(!m_keyed.declares(canonical))
            return std::nullopt;
        const std::string container =
                join_segment(join_range(segs, 0, len - 1),
                             std::string(key_path::base_name(segs[len - 1])));
        return keyed_site{canonical, container, join_range(segs, len, segs.size()), segs[len - 1]};
    }

    std::optional<std::string> identifier_fault(const keyed_site &site, const std::string &value) const
    {
        if(site.suffix != m_keyed.field_of(site.canonical))
            return std::nullopt;
        return empty_value_fault(nucleus::format("identifier '{}' of keyed collection '{}'", site.suffix, site.canonical), value);
    }

    static std::string join_range(const std::vector<std::string> &segs,
                                  std::size_t first, std::size_t last)
    {
        std::string joined;
        for(std::size_t i = first; i < last; ++i)
        {
            if(!joined.empty())
                joined += key_path::separator;
            joined += segs[i];
        }
        return joined;
    }
};

}

#endif
