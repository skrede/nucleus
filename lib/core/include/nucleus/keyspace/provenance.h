#ifndef HPP_GUARD_NUCLEUS_KEYSPACE_PROVENANCE_H
#define HPP_GUARD_NUCLEUS_KEYSPACE_PROVENANCE_H

#include "nucleus/identity.h"

#include <map>
#include <string>
#include <cstddef>
#include <utility>
#include <optional>

namespace nucleus {

// The answer to "why is this value X?" for one key: the layer that won and the
// opaque owner token of the source that produced the winning value. A layer is a
// precedence rank plus a host-readable label (e.g. "argv", "base-document"); core
// stores the label verbatim and never branches on it. The token is carried but,
// per the owner_token contract, only ever compared -- never interpreted.
struct origin
{
    // Precedence rank of the winning layer (higher wins; see precedence.h).
    std::size_t rank = 0;
    // Host-readable label of the winning source/layer, surfaced verbatim.
    std::string layer;
    // The opaque owner token of the winning source.
    owner_token owner;
    // The within-inheritance-chain layer ordinal, set only for entries that
    // came from an inheritance chain (base lowest, derived higher). Absent for
    // flat sources. Independent of `rank`, which is the precedence across sources.
    std::optional<std::size_t> inheritance_layer;
};

// The provenance map: key path -> winning origin, written in the SAME fold step that
// sets the value so the two cannot diverge. Like the keyspace it is built mutable
// during the load and copied out into the immutable config.
class provenance
{
public:
    provenance() = default;

    // The last origin recorded for a key wins. The rank of the first one, and the first and
    // last inheritance layers, are kept beside it and survive every overwrite.
    void record(const std::string &key, origin where)
    {
        m_first_ranks.try_emplace(key, where.rank);
        if(where.inheritance_layer.has_value())
        {
            m_first_inheritance_layers.try_emplace(key, where.inheritance_layer.value());
            m_last_inheritance_layers.insert_or_assign(key, where.inheritance_layer.value());
        }
        m_origins.insert_or_assign(key, std::move(where));
    }

    // Drops the origin at `key` (no-op when absent) -- the counterpart of record()
    // for entries the load re-lays under a different path, so provenance never names
    // a key the keyspace no longer holds.
    void forget(const std::string &key)
    {
        m_origins.erase(key);
        m_first_ranks.erase(key);
        m_first_inheritance_layers.erase(key);
        m_last_inheritance_layers.erase(key);
    }

    const origin *of(const std::string &key) const
    {
        auto it = m_origins.find(key);
        return it == m_origins.end() ? nullptr : &it->second;
    }

    // The rank first recorded for `key`, whatever overwrote it since; null when nothing is
    // recorded for the key.
    const std::size_t *first_rank_of(const std::string &key) const
    {
        auto it = m_first_ranks.find(key);
        return it == m_first_ranks.end() ? nullptr : &it->second;
    }

    // The inheritance layer first recorded for `key`; null when no origin recorded for the key
    // had one, as when only flat sources wrote it.
    const std::size_t *first_inheritance_layer_of(const std::string &key) const
    {
        auto it = m_first_inheritance_layers.find(key);
        return it == m_first_inheritance_layers.end() ? nullptr : &it->second;
    }

    // The inheritance layer last recorded for `key`, which an origin without one leaves in
    // place; null as for the first.
    const std::size_t *last_inheritance_layer_of(const std::string &key) const
    {
        auto it = m_last_inheritance_layers.find(key);
        return it == m_last_inheritance_layers.end() ? nullptr : &it->second;
    }

    // Number of origins recorded.
    std::size_t size() const { return m_origins.size(); }

    // Returns the winning-origins map for every key recorded.
    const std::map<std::string, origin> &all() const
    {
        return m_origins;
    }

private:
    std::map<std::string, origin>      m_origins;
    std::map<std::string, std::size_t> m_first_ranks;
    std::map<std::string, std::size_t> m_first_inheritance_layers;
    std::map<std::string, std::size_t> m_last_inheritance_layers;
};

}

#endif
