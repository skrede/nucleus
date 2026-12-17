#ifndef HPP_GUARD_NUCLEUS_TESTS_KNOWN_FAILING_STRAIN_STRAIN_TEST_SUPPORT_H
#define HPP_GUARD_NUCLEUS_TESTS_KNOWN_FAILING_STRAIN_STRAIN_TEST_SUPPORT_H

#include "known_failing/load_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include <string>
#include <cstdint>
#include <utility>

namespace nucleus::known_failing {

enum class server_shape : uint8_t
{
    strain,
    plain,
};

inline config_space server_space(server_shape shape)
{
    const anchor   server = anchor::keyspace("cluster/server");
    const anchor   route  = anchor::keyspace("cluster/server/route");
    schema_element name   = shape == server_shape::strain ? primary_key_element("name", server) : element("name", server);
    return sealed_space({element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), std::move(name), element("port", server),
                         repeated_element("route", server), element("port", route), element("method", route)});
}

// A layer writes into the strain below its key value, and into a plain server directly.
inline std::string server_path(server_shape shape)
{
    return shape == server_shape::strain ? "cluster/server/primary" : "cluster/server";
}

}

#endif
