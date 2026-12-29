#ifndef HPP_GUARD_NUCLEUS_TESTS_XML_EMPTY_CONTAINER_SUPPORT_H
#define HPP_GUARD_NUCLEUS_TESTS_XML_EMPTY_CONTAINER_SUPPORT_H

#include "support/builder_result_test_support.h"

#include "nucleus/capability.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/constraint_group.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/value.h"

#include "nucleus/config_source/config_source.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <functional>

namespace nucleus::empty_container_test {

using groups = std::function<void(config_space_builder &)>;

inline const anchor below_auth = anchor::keyspace("cluster/server/auth");

struct marking_source
{
    std::vector<std::string> paths;

    capability_descriptor capabilities() const { return {capability::nesting, capability::duplicate_keys, capability::ordering}; }

    config_source_result pull() const
    {
        config_source_batch batch;
        for(const std::string &path : paths)
            batch.entries.push_back(make_entry(path, value::empty_element(), capabilities()));
        return batch;
    }
};

// cluster / server (keyed when asked) / {auth / {tls / ca, plain / user, mode}, node[] / {tls / ca, plain / user}}
inline config_space servers(const groups &extra, bool keyed = false)
{
    config_space_builder builder;
    const anchor         below_node = anchor::keyspace("cluster/server/node");
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), element("auth", anchor::keyspace("cluster/server")),
                                      element("tls", below_auth), element("ca", anchor::keyspace("cluster/server/auth/tls")), element("plain", below_auth),
                                      element("user", anchor::keyspace("cluster/server/auth/plain")), element("mode", below_auth), repeated_element("node", anchor::keyspace("cluster/server")),
                                      element("tls", below_node), element("ca", anchor::keyspace("cluster/server/node/tls")), element("plain", below_node),
                                      element("user", anchor::keyspace("cluster/server/node/plain"))})
        REQUIRE(builder.register_element(each));
    if(keyed)
        REQUIRE(builder.register_element(primary_key_element("name", anchor::keyspace("cluster/server"))));
    extra(builder);
    return builder_result_test::built(builder);
}

inline groups bounded(group_bound bound, std::size_t count, const anchor &at = below_auth)
{
    return [bound, count, at](config_space_builder &builder)
    {
        exclusion_group group("credentials", at);
        group.members({"tls", "plain"});
        REQUIRE(builder.register_constraint_group(bound == group_bound::exactly ? group.exactly(count) : bound == group_bound::at_least ? group.at_least(count)
                                                                                                                                        : group.at_most(count)));
    };
}

inline std::string in_server(const std::string &content, const std::string &name = {})
{
    return "<cluster><server" + (name.empty() ? std::string{} : " name=\"" + name + "\"") + ">" + content + "</server></cluster>";
}

inline std::string refused(const std::string &reason)
{
    return "schema_violation: schema validation failed:\n  - " + reason;
}

inline std::string refused_group(const std::string &instance, const std::string &bound, std::size_t active, const std::string &members)
{
    return refused("constraint group 'credentials' on '" + instance + "' requires " + bound + " 1 active member(s) but " + std::to_string(active) + " are active: " + members);
}

}

#endif
