#ifndef HPP_GUARD_NUCLEUS_RESOLVE_KEYED_DIVERT_H
#define HPP_GUARD_NUCLEUS_RESOLVE_KEYED_DIVERT_H

#include "nucleus/resolve/layer_fold.h"
#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/repeated_sweep.h"
#include "nucleus/resolve/keyed_merge_state.h"
#include "nucleus/resolve/keyed_flat_grouping.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/provenance.h"
#include "nucleus/keyspace/canonical_path.h"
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
    keyed_divert(keyed_merge_state &keyed, const schema_registry &schema, const layer_fold &layers, const repeated_sweep &sweep)
            : m_keyed(keyed)
            , m_layers(layers)
            , m_sweep(sweep)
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
            if(auto parked = park(path, *site, entry, value, layer); !parked)
                return unexpected(parked.error());
            return true;
        }
        return false;
    }

private:
    keyed_merge_state     &m_keyed;
    const layer_fold      &m_layers;
    const repeated_sweep  &m_sweep;
    keyed_flat_grouping    m_grouping;
    const schema_registry &m_schema;

    expected<void, resolve_fold_error>
    park(const key_path &path, const keyed_site &site, const keyspace_entry &entry, std::string &value, const layered_handle &layer)
    {
        if(auto empty = identifier_fault(site, value))
            return unexpected(error{errc::schema_violation, nucleus::format("source '{}': entry '{}': {}", layer.label, entry.path, *empty)});
        auto slot = m_grouping.slot(site, m_keyed.field_of(site.canonical), entry, layer.label, repeated_leaf(path));
        if(!slot)
            return unexpected(slot.error());
        if(auto addressed = require_addressed(site, slot.value().ordinal, entry, layer); !addressed)
            return addressed;
        m_keyed.divert(site.container, site.canonical, site.names_instance,
                       keyed_merge_state::keyed_instance_entry{
                               layer.rank, slot.value().ordinal, std::move(slot.value().suffix), std::move(value),
                               origin{layer.rank, layer.label, layer.owner, layer.inheritance_layer}});
        return {};
    }

    // Must agree with repeated_placement: a declared repeated leaf written without its own ordinal is minted the next one.
    bool repeated_leaf(const key_path &path) const
    {
        const std::string declared = m_schema.canonical(path.str()).declared;
        return m_layers.repeated_declared().contains(declared) && !m_layers.repeated_containers().contains(declared) &&
                !key_path::is_indexed_segment(path.leaf());
    }

    // The keyed segment is indexed in the readdressed path, so only the repeated containers above and below the site are
    // judged; the site is the shortest keyed prefix, so no keyed collection lies above it.
    expected<void, resolve_fold_error>
    require_addressed(const keyed_site &site, std::size_t ordinal, const keyspace_entry &entry, const layered_handle &layer) const
    {
        const std::string instance    = site.container + "[" + std::to_string(ordinal) + "]";
        auto              readdressed = key_path::parse(site.suffix.empty() ? instance : instance + key_path::separator + site.suffix);
        if(!readdressed)
            return unexpected(error{errc::malformed_source, nucleus::format("internal invariant violation: readdressed path '{}' of a keyed "
                                                                            "entry failed to parse: {}",
                                                                            instance, readdressed.error())});
        return m_sweep.require_addressed(m_layers.repeated_containers(), readdressed.value(), entry, layer);
    }

    std::optional<keyed_site>
    site_at(const std::vector<std::string> &segs, std::size_t len) const
    {
        const auto prefix = key_path::parse(join_range(segs, 0, len));
        if(!prefix)
            return std::nullopt;
        canonical_path at = m_schema.canonical(prefix.value().str());
        if(!m_keyed.declares(at.declared))
            return std::nullopt;
        const std::string container =
                join_segment(join_range(segs, 0, len - 1),
                             std::string(key_path::base_name(segs[len - 1])));
        return keyed_site{std::move(at.declared), container, join_range(segs, len, segs.size()), segs[len - 1], !at.key.empty()};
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
