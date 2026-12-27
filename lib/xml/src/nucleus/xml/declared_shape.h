#ifndef HPP_GUARD_NUCLEUS_XML_DECLARED_SHAPE_H
#define HPP_GUARD_NUCLEUS_XML_DECLARED_SHAPE_H

#include "element_shape.h"

#include "nucleus/schema/projection.h"

#include "nucleus/keyspace/canonical_path.h"

#include <pugixml.hpp>

#include <string_view>

namespace nucleus::xml {

inline bool is_leaf_element(const pugi::xml_node &node, std::string_view path, const schema_projection &projection)
{
    return is_bare(node) && !projection.is_repeated_container(projection.canonical(path).declared);
}

// Whether siblings may share the path. A path that ends in a key is an undeclared element beneath an anonymous instance.
inline bool repeats(std::string_view path, const schema_projection &projection)
{
    const canonical_path at = projection.canonical(path);
    return !at.ends_in_key && (projection.is_repeated(at.declared) || projection.key_of(path) != nullptr);
}

// An undeclared element beneath an anonymous instance reads as that instance's key, so its declared form is the container; it
// holds a value all the same, and the core refuses it.
inline bool holds_nothing(const pugi::xml_node &leaf, std::string_view path, const schema_projection &projection)
{
    const canonical_path at = projection.canonical(path);
    return !at.ends_in_key && projection.is_container(at.declared) && !has_text_content(leaf);
}

}

#endif
