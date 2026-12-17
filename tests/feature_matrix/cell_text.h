#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_CELL_TEXT_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_CELL_TEXT_H

#include "feature_matrix/axes.h"

#include <ostream>
#include <string_view>

namespace nucleus::feature_matrix {

inline std::string_view to_string(collection_mode mode)
{
    switch(mode)
    {
        case collection_mode::by_ordinal: return "by_ordinal";
        case collection_mode::unite:      return "unite";
        case collection_mode::by_key:     return "by_key";
    }
    return "unknown";
}

inline std::string_view to_string(strain_kind strain)
{
    switch(strain)
    {
        case strain_kind::no_strain:  return "no_strain";
        case strain_kind::closed:     return "closed";
        case strain_kind::until_next: return "until_next";
        case strain_kind::file_level: return "file_level";
    }
    return "unknown";
}

inline std::string_view to_string(overlay_kind overlay)
{
    switch(overlay)
    {
        case overlay_kind::no_overlay:    return "no_overlay";
        case overlay_kind::indexed:       return "indexed";
        case overlay_kind::unindexed:     return "unindexed";
        case overlay_kind::plain_ordinal: return "plain_ordinal";
        case overlay_kind::whole:         return "whole";
        case overlay_kind::nested_only:   return "nested_only";
        case overlay_kind::whole_runtime: return "whole_runtime";
    }
    return "unknown";
}

inline std::string_view to_string(leaf_shape leaf)
{
    switch(leaf)
    {
        case leaf_shape::scalar:        return "scalar";
        case leaf_shape::repeated_leaf: return "repeated_leaf";
        case leaf_shape::container:     return "container";
    }
    return "unknown";
}

inline std::string_view to_string(anchor_place place)
{
    switch(place)
    {
        case anchor_place::root:           return "root";
        case anchor_place::nested:         return "nested";
        case anchor_place::under_repeated: return "under_repeated";
    }
    return "unknown";
}

inline std::string_view to_string(artifact_kind artifact)
{
    switch(artifact)
    {
        case artifact_kind::xml:  return "xml";
        case artifact_kind::env:  return "env";
        case artifact_kind::argv: return "argv";
    }
    return "unknown";
}

inline std::ostream &operator<<(std::ostream &out, const cell &at)
{
    return out << to_string(at.mode) << '/' << to_string(at.strain) << '/' << to_string(at.overlay) << '/'
               << to_string(at.leaf) << '/' << to_string(at.place) << '/' << to_string(at.artifact);
}

}

#endif
