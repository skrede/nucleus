#include "feature_matrix/single_layer/single_layer.h"

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus::feature_matrix;

namespace {

const std::string node = "cluster/server/node[0]/";

cell overlaid_by(overlay_kind overlay)
{
    return {collection_mode::by_key, strain_kind::until_next, overlay, leaf_shape::repeated_leaf, anchor_place::under_repeated, artifact_kind::xml};
}

supplied_value from_base(const std::string &path)
{
    return {node + path, 0, "path:base.xml"};
}

supplied_value from_derived(const std::string &path)
{
    return {node + path, 1, "path:derived.xml"};
}

supplied_value from_overlay(const std::string &path)
{
    return {node + path, 2, "stack[0]"};
}

void check_reported(overlay_kind overlay, const std::vector<supplied_value> &supplied, const std::string &reason)
{
    const verdict seen = mixed_units(layers_of_units(overlaid_by(overlay), supplied));
    CHECK(seen.result == outcome::violated);
    CHECK(seen.reason == reason);
}

}

TEST_CASE("a route that mixes the base with the overlay is reported", "[feature_matrix][single_layer]")
{
    const std::string reason = "1 mixed: path:base.xml + stack[0] in cluster/server/node[0]/route[0];";
    check_reported(overlay_kind::indexed, {from_base("label"), from_overlay("route[0]/id"), from_base("route[0]/port"), from_base("route[1]/id")}, reason);
    check_reported(overlay_kind::unindexed, {from_overlay("route[0]/id"), from_overlay("route[0]/hop[0]"), from_base("route[0]/hop[1]")}, reason);
    check_reported(overlay_kind::nested_only, {from_base("route[0]/port"), from_overlay("route[0]/id")}, reason);
}

TEST_CASE("a node that mixes the base with the derived document is reported", "[feature_matrix][single_layer]")
{
    const std::string reason = "1 mixed: path:base.xml + path:derived.xml in cluster/server/node[0];";
    check_reported(overlay_kind::indexed, {from_base("label"), from_derived("route[0]/id"), from_overlay("route[1]/id")}, reason);
    check_reported(overlay_kind::no_overlay, {from_base("route[0]/id"), from_derived("route[1]/id")}, reason);
}

TEST_CASE("a node that mixes the base with an overlay of whole instances is reported", "[feature_matrix][single_layer]")
{
    for(const overlay_kind overlay : {overlay_kind::whole, overlay_kind::whole_runtime})
        check_reported(overlay, {from_base("label"), from_overlay("route[0]/id")}, "1 mixed: path:base.xml + stack[0] in cluster/server/node[0];");
}

TEST_CASE("a route of the overlay beside one of the base holds", "[feature_matrix][single_layer]")
{
    const std::vector<supplied_value> supplied{from_base("label"), from_base("route[0]/id"), from_overlay("route[1]/id"), from_overlay("route[1]/hop[0]")};
    for(const overlay_kind overlay : {overlay_kind::indexed, overlay_kind::unindexed, overlay_kind::nested_only})
        CHECK(mixed_units(layers_of_units(overlaid_by(overlay), supplied)).result == outcome::holds);
}
