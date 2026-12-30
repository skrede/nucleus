#ifndef HPP_GUARD_NUCLEUS_CONFIG_SOURCE_SOURCE_CONCEPT_H
#define HPP_GUARD_NUCLEUS_CONFIG_SOURCE_SOURCE_CONCEPT_H

#include "nucleus/config_source/config_source.h"
#include "nucleus/config_source/inherit_declaration.h"

#include "nucleus/capability.h"

#include <cstddef>
#include <concepts>

namespace nucleus {

// The compile-time contract a source must satisfy: declare capabilities and produce a batch.
//
// pull() re-callability: pull() MUST be callable more than once on the same source and produce
// a valid batch each time. A single load can pull one source twice -- the inheritance chain
// walker re-pulls a parent -- so pull() must not consume or invalidate the source's state.
//
// Buffer-lifetime rule for document-backed sources: if pull() returns entries whose values are
// VIEWS into a parser-owned arena, the batch MUST carry ownership of that arena in its
// retained_buffer. Resolution copies values out and drops the batch only then; a source
// that returns views without pinning the arena would dangle the instant the batch is released.
template<typename S>
concept config_source =
        requires(S s) {
            { s.capabilities() } -> std::convertible_to<capability_descriptor>;
            { s.pull() } -> std::convertible_to<config_source_result>;
        };

// Detected (never required): a source that accepts a schema-derived projection before pull().
template<typename S>
concept projects_source =
        config_source<S> &&
        requires(S s, const schema_projection &p) { s.apply_projection(p); };

// Detected (never required): a source that declares an inheritance chain parent after pull().
template<typename S>
concept inheriting_source =
        config_source<S> &&
        requires(const S s) {
            { s.inheritance() } -> std::convertible_to<inherit_declaration>;
        };

namespace detail {

// True for a source whose plain ordinal segment, `node/0/port`, overrides one field of an instance that exists; from any other
// source it names the instance as `node[0]/port` does.
template<typename S>
inline constexpr bool patches_by_plain_ordinal = requires(const S s) { { s.anchor_depth() } -> std::convertible_to<std::size_t>; };

}

}

#endif
