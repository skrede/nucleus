#ifndef HPP_GUARD_NUCLEUS_TESTS_ARGV_OVERRIDE_ORDINAL_TEST_SUPPORT_H
#define HPP_GUARD_NUCLEUS_TESTS_ARGV_OVERRIDE_ORDINAL_TEST_SUPPORT_H

#include "argv/plain_ordinal_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

namespace nucleus::override_ordinal_test {

using plain_ordinal_test::argv_layer;
using plain_ordinal_test::loaded;
using plain_ordinal_test::runtime_layer;
using plain_ordinal_test::values;

// cluster / {node[] / {label, port, tag[], way[] / {port, via}},
//            server (keyed by name) / {user (unique), host, tag[], node[] / {port, tag[], way[] / {port, via}}, route[] merged by id / leg[] / via}}
inline config_space node_space()
{
    const anchor         cluster = anchor::keyspace("cluster");
    const anchor         server  = anchor::keyspace("cluster/server");
    const anchor         route   = anchor::keyspace("cluster/server/route");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", cluster), primary_key_element("name", server), unique_element("user", server), element("host", server),
                                      repeated_element("tag", server), merging(repeated_element("route", server), merge_mode::unite), element("id", route), repeated_element("leg", route),
                                      element("via", anchor::keyspace("cluster/server/route/leg"))})
        REQUIRE(builder.register_element(each));
    for(const std::string parent : {"cluster", "cluster/server"})
    {
        const anchor node = anchor::keyspace(parent + "/node");
        const anchor way  = anchor::keyspace(parent + "/node/way");
        for(const schema_element &each : {repeated_element("node", anchor::keyspace(parent)), element("label", node), element("port", node), repeated_element("tag", node),
                                          repeated_element("way", node), element("port", way), element("via", way)})
            REQUIRE(builder.register_element(each));
    }
    REQUIRE(builder.register_identity_group(identity_group("routes", server).members({"route"}).field("id")));
    return builder_result_test::built(builder);
}

// The flags above one lower layer and below another.
inline std::string patched(values below, std::vector<std::string> flags, values above = {}, const load_options &options = {})
{
    return loaded(node_space(), options, runtime_layer(std::move(below)), argv_layer(std::move(flags)), runtime_layer(std::move(above)));
}

}

#endif
