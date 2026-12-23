#ifndef HPP_GUARD_NUCLEUS_TESTS_SCHEMA_LEAF_LIST_TEST_SUPPORT_H
#define HPP_GUARD_NUCLEUS_TESTS_SCHEMA_LEAF_LIST_TEST_SUPPORT_H

#include "argv/plain_ordinal_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include <catch2/catch_test_macros.hpp>

namespace nucleus::leaf_list_test {

using plain_ordinal_test::argv_layer;
using plain_ordinal_test::loaded;
using plain_ordinal_test::policies;
using plain_ordinal_test::runtime_layer;
using plain_ordinal_test::until_next;
using plain_ordinal_test::values;

// top[], cluster / {tag[], node[] / {label, port, tag[]},
//                   server (keyed by name) / {user (unique), tag[], node[] / {port, tag[]}, route[] / {id, hop[], leg[] / stop[]}}}
inline config_space list_space(merge_mode routes = merge_mode::replace_by_ordinal)
{
    const anchor         cluster = anchor::keyspace("cluster");
    const anchor         node    = anchor::keyspace("cluster/node");
    const anchor         server  = anchor::keyspace("cluster/server");
    const anchor         inner   = anchor::keyspace("cluster/server/node");
    const anchor         route   = anchor::keyspace("cluster/server/route");
    config_space_builder builder;
    for(const schema_element &each : {repeated_element("top", anchor::root()), element("cluster", anchor::root()), repeated_element("tag", cluster), repeated_element("node", cluster),
                                      element("label", node), element("port", node), repeated_element("tag", node), element("server", cluster), primary_key_element("name", server),
                                      unique_element("user", server), repeated_element("tag", server), repeated_element("node", server), element("port", inner), repeated_element("tag", inner),
                                      merging(repeated_element("route", server), routes), element("id", route), repeated_element("hop", route), repeated_element("leg", route),
                                      repeated_element("stop", anchor::keyspace("cluster/server/route/leg"))})
        REQUIRE(builder.register_element(each));
    if(routes != merge_mode::replace_by_ordinal)
        REQUIRE(builder.register_identity_group(identity_group("routes", server).members({"route"}).field("id")));
    return builder_result_test::built(builder);
}

}

#endif
