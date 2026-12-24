#ifndef HPP_GUARD_NUCLEUS_RESOLVE_CLI_ORDINAL_H
#define HPP_GUARD_NUCLEUS_RESOLVE_CLI_ORDINAL_H

#include "nucleus/resolve/resolve_types.h"
#include "nucleus/resolve/ordinal_patches.h"
#include "nucleus/resolve/replacement_index.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/expected.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"
#include "nucleus/keyspace/keyspace.h"
#include "nucleus/keyspace/provenance.h"

#include "nucleus/schema/schema_registry.h"
#include "nucleus/schema/schema_containers.h"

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

// A bare decimal segment under a repeated container names one of its instances. From argv it overrides a field of an instance that
// exists, which only the slice settles, so such a write is parked until then.
class cli_ordinal
{
    struct cli_rebracket_state
    {
        const std::set<std::string> &repeated;
        std::string_view             label;
        std::string_view             source_path;
        std::vector<std::size_t>     plain;
        std::vector<std::string>     segments;
        std::optional<std::uint64_t> ordinal;
        std::string                  prefix;
    };

public:
    explicit cli_ordinal(const schema_registry &schema)
            : m_schema(schema)
    {
    }

    void reset()
    {
        m_parked.clear();
        m_list_overrides.clear();
    }

    bool any_parked() const { return !m_parked.empty(); }

    // True when the write was parked; false leaves the entry to the fold.
    expected<bool, resolve_fold_error> defer(
            const key_path &path, const std::set<std::string> &repeated,
            const keyspace_entry &entry, std::string &expanded,
            const layered_handle &layer)
    {
        if(!layer.handle->patches_by_plain_ordinal())
            return false;
        cli_rebracket_state state{repeated, layer.label, entry.path, {}, {}, {}, {}};
        auto                rebracketed = rebracket_cli_ordinals(state, path);
        if(!rebracketed)
            return unexpected(rebracketed.error());
        if(!state.ordinal)
            return false;
        if(key_path::is_indexed_segment(state.segments.back()))
            m_list_overrides.emplace(layer.rank, m_schema.canonical_text(key_path{state.segments}));
        m_parked.push_back(
                {*state.ordinal, std::move(state.prefix),
                 key_path{std::move(state.segments)}, value::owned(std::move(expanded)),
                 origin{layer.rank, layer.label, layer.owner, layer.inheritance_layer}, std::move(state.plain)});
        return true;
    }

    // Which list an override addresses is known only after the fold, so it may be any with that declared path.
    bool may_override(const std::string &declared, const layered_handle &layer) const { return m_list_overrides.contains({layer.rank, declared}); }

    // The path of the last write that was parked, every ordinal in brackets.
    const key_path &latest() const { return m_parked.back().path; }

    // The path with each plain ordinal in brackets: node/0/port becomes node[0]/port.
    expected<key_path, resolve_fold_error> addressed(
            const key_path &path, const std::set<std::string> &repeated,
            const keyspace_entry &entry, const layered_handle &layer) const
    {
        if(std::ranges::none_of(path.segments(), decimal))
            return path;
        cli_rebracket_state state{repeated, layer.label, entry.path, {}, {}, {}, {}};
        if(auto rebracketed = rebracket_cli_ordinals(state, path); !rebracketed)
            return unexpected(rebracketed.error());
        return key_path{std::move(state.segments)};
    }

    // `kept_out` holds the ranks of the layers that the scope policy keeps out of what the load gives.
    expected<void, resolve_fold_error> apply(keyspace &building, provenance &prov, const replacement_index &replaced, const std::set<std::size_t> &kept_out,
                                             const std::set<std::string> &closing) const
    {
        patch_references admitted(m_parked.begin(), m_parked.end());
        std::erase_if(admitted, [&kept_out](const ordinal_patch &patch)
                      { return kept_out.contains(patch.prov.rank); });
        return ordinal_patches(std::move(admitted), building, prov, replaced, primary_keyed_container(m_schema.elements()), closing).apply();
    }

    const std::vector<ordinal_patch> &parked() const { return m_parked; }

private:
    const schema_registry     &m_schema;
    std::vector<ordinal_patch> m_parked;
    // By the rank of the layer and the declared path.
    std::set<std::pair<std::size_t, std::string>> m_list_overrides;

    expected<void, resolve_fold_error>
    rebracket_cli_ordinals(cli_rebracket_state &state, const key_path &path) const
    {
        for(const std::string &segment : path.segments())
        {
            auto rebracketed = rebracket_cli_segment(state, segment);
            if(!rebracketed)
                return unexpected(rebracketed.error());
        }
        return {};
    }

    static bool decimal(std::string_view segment)
    {
        return !segment.empty() && std::ranges::all_of(segment, [](char c)
                                                       { return c >= '0' && c <= '9'; });
    }

    expected<void, resolve_fold_error>
    rebracket_cli_segment(cli_rebracket_state &state, const std::string &segment) const
    {
        const key_path container{decimal(segment) ? state.segments : std::vector<std::string>{}};
        if(container.empty() || !state.repeated.contains(m_schema.canonical_text(container)))
        {
            state.segments.push_back(segment);
            return {};
        }
        auto parsed = cli_ordinal_of(state, segment);
        if(!parsed)
            return unexpected(parsed.error());
        state.ordinal = parsed.value();
        state.prefix  = container.str();
        state.plain.push_back(state.segments.size() - 1);
        state.segments.back() += "[" + std::to_string(*state.ordinal) + "]";
        return {};
    }

    static expected<std::uint64_t, resolve_fold_error>
    cli_ordinal_of(const cli_rebracket_state &state, std::string_view segment)
    {
        auto ordinal = key_path::ordinal_in_domain(segment);
        if(!ordinal)
            return unexpected(error{errc::malformed_source, nucleus::format("source '{}': malformed key path '{}': CLI ordinal segment "
                                                                            "'{}' is above the maximum ordinal {}",
                                                                            state.label, state.source_path, segment, key_path::max_ordinal)});
        return *ordinal;
    }
};

}

#endif
