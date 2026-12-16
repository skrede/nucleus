#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_OVERLAY_FACTORY_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_OVERLAY_FACTORY_H

#include "feature_matrix/axes.h"
#include "feature_matrix/document_factory.h"

#include <string>

namespace nucleus::feature_matrix {

// Uniting layers refuses an identifier both of them carry, and replacing by key needs one.
inline std::string overlay_id(const cell &at)
{
    return at.mode == collection_mode::by_key ? "a" : "z";
}

inline document whole_document(const cell &at)
{
    return document_of(at, "overlay", "", {overlay_id(at)});
}

inline entries flat_entries(const cell &at)
{
    return route_entries(at, 0, overlay_id(at), "overlay");
}

// What the overlay supplies, whatever carries it.
inline entries overlay_entries(const cell &at)
{
    switch(at.overlay)
    {
        case overlay_kind::no_overlay:    return {};
        case overlay_kind::indexed:
        case overlay_kind::unindexed:     return flat_entries(at);
        case overlay_kind::plain_ordinal: return {{route_path(at, 0) + "/port", "overlay-patched-port"}};
        case overlay_kind::whole:         return whole_document(at).values;
        case overlay_kind::nested_only:   return {{route_path(at, 0) + "/id", overlay_id(at)}};
    }
    return {};
}

// A keyed route loses its ordinal, since its identifier places it. A repeated leaf always does.
inline std::string unindexed_path(const cell &at, std::string path)
{
    const std::string route = route_path(at, 0);
    if(keyed(at))
        path.replace(0, route.size(), route.substr(0, route.rfind('[')));
    if(path.ends_with(']'))
        path.erase(path.rfind('['));
    return path;
}

inline std::string plain_ordinal_flag(const std::string &path, const std::string &value)
{
    std::string flag = "--";
    for(const char each : path)
        if(each != ']')
            flag += each == '/' || each == '[' ? '-' : each;
    return flag + "=" + value;
}

}

#endif
