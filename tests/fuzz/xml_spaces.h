#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_XML_SPACES_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_XML_SPACES_H

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <vector>
#include <cstdlib>
#include <utility>

namespace nucleus::fuzz {

// Aborts instead of reporting, since a fuzz target links no test framework.
inline config_space sealed(const std::vector<schema_element> &elements)
{
    config_space_builder builder;
    for(const schema_element &element : elements)
        if(!builder.register_element(element))
            std::abort();
    auto space = std::move(builder).build();
    if(!space)
        std::abort();
    return std::move(space).value();
}

inline config_space cluster_space()
{
    const anchor cluster = anchor::keyspace("cluster");
    const anchor node    = anchor::keyspace("cluster/node");
    const anchor server  = anchor::keyspace("cluster/server");
    const anchor route   = anchor::keyspace("cluster/server/route");
    return sealed({element("cluster", anchor::root()), element("host", cluster), repeated_element("tag", cluster),
                   repeated_element("node", cluster), required_element("port", node), element("tls", node),
                   element("cert", anchor::keyspace("cluster/node/tls")),
                   element("server", cluster), primary_key_element("name", server), element("port", server), element("tls", server),
                   element("cert", anchor::keyspace("cluster/server/tls")), element("key", anchor::keyspace("cluster/server/tls")),
                   repeated_element("route", server), element("port", route), element("tls", route),
                   element("cert", anchor::keyspace("cluster/server/route/tls"))});
}

inline config_space server_space()
{
    const anchor server = anchor::keyspace("server");
    return sealed({element("server", anchor::root()), primary_key_element("name", server), element("port", server), element("tls", server),
                   element("cert", anchor::keyspace("server/tls")), repeated_element("tag", server)});
}

}

#endif
