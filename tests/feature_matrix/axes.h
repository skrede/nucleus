#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_AXES_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_AXES_H

#include <array>
#include <vector>
#include <compare>
#include <cstddef>
#include <cstdint>

namespace nucleus::feature_matrix {

enum class collection_mode : std::uint8_t
{
    by_ordinal,
    unite,
    by_key,
};

enum class strain_kind : std::uint8_t
{
    no_strain,
    closed,
    until_next,
    file_level,
};

enum class overlay_kind : std::uint8_t
{
    no_overlay,
    indexed,
    unindexed,
    plain_ordinal,
    whole,
    nested_only,
    whole_runtime,
};

enum class leaf_shape : std::uint8_t
{
    scalar,
    repeated_leaf,
    container,
};

enum class anchor_place : std::uint8_t
{
    root,
    nested,
    under_repeated,
};

enum class artifact_kind : std::uint8_t
{
    xml,
    env,
    argv,
};

struct cell
{
    collection_mode mode;
    strain_kind     strain;
    overlay_kind    overlay;
    leaf_shape      leaf;
    anchor_place    place;
    artifact_kind   artifact;

    std::strong_ordering operator<=>(const cell &) const = default;
};

using cell_digits = std::array<std::uint8_t, 6>;

inline constexpr cell_digits extents{3, 4, 7, 3, 3, 3};

inline cell_digits digits_of(const cell &at)
{
    return {static_cast<std::uint8_t>(at.mode), static_cast<std::uint8_t>(at.strain), static_cast<std::uint8_t>(at.overlay),
            static_cast<std::uint8_t>(at.leaf), static_cast<std::uint8_t>(at.place), static_cast<std::uint8_t>(at.artifact)};
}

inline cell cell_at(std::uint32_t index)
{
    cell_digits digits{};
    for(std::size_t axis = extents.size(); axis-- > 0; index /= extents[axis])
        digits[axis] = static_cast<std::uint8_t>(index % extents[axis]);
    return {static_cast<collection_mode>(digits[0]), static_cast<strain_kind>(digits[1]), static_cast<overlay_kind>(digits[2]),
            static_cast<leaf_shape>(digits[3]), static_cast<anchor_place>(digits[4]), static_cast<artifact_kind>(digits[5])};
}

inline bool keyed(const cell &at)
{
    return at.mode != collection_mode::by_ordinal;
}

inline bool strained(const cell &at)
{
    return at.strain != strain_kind::no_strain;
}

// Two sources carry the same whole instances.
inline bool whole_instances(const cell &at)
{
    return at.overlay == overlay_kind::whole || at.overlay == overlay_kind::whole_runtime;
}

// An ordinal stands at every repeated step, the leaf included.
inline bool writes_resolved_paths(const cell &at)
{
    return at.overlay == overlay_kind::indexed || at.overlay == overlay_kind::whole_runtime;
}

inline bool legal(const cell &at)
{
    if(at.overlay == overlay_kind::nested_only)
        return at.place == anchor_place::under_repeated;
    if(at.overlay == overlay_kind::unindexed)
        return keyed(at) || at.leaf == leaf_shape::repeated_leaf;
    return true;
}

inline std::vector<cell> legal_cells()
{
    std::uint32_t count = 1;
    for(const std::uint8_t extent : extents)
        count *= extent;
    std::vector<cell> cells;
    for(std::uint32_t index = 0; index < count; ++index)
        if(const cell at = cell_at(index); legal(at))
            cells.push_back(at);
    return cells;
}

}

#endif
