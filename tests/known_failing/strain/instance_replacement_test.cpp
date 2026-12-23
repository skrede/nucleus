#include "known_failing/strain/strain_test_support.h"

#include "known_failing/load_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/argv/argv_source.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

std::string flat_layer_over_server(server_shape shape)
{
    const std::string server = server_path(shape);
    runtime_source    lower({{server + "/name", "primary"}, {server + "/route[0]/port", "10"}, {server + "/route[0]/method", "GET"}, {server + "/route[1]/port", "11"}});
    runtime_source    upper({{"cluster/server/route[0]/port", "20"}});
    return outcome(load_config(server_space(shape), source_stack{std::move(lower), std::move(upper)}));
}

std::string server_over_flat_layer(server_shape shape)
{
    const std::string server = server_path(shape);
    runtime_source    lower({{"cluster/server/route[0]/method", "PUT"}});
    runtime_source    upper({{server + "/name", "primary"}, {server + "/route[0]/port", "10"}});
    return outcome(load_config(server_space(shape), source_stack{std::move(lower), std::move(upper)}));
}

template<typename... Lower>
std::string label_over(Lower... lower)
{
    const config_space space = sealed_space({element("cluster", anchor::root()), repeated_element("node", anchor::keyspace("cluster")),
                                             element("port", anchor::keyspace("cluster/node")), element("label", anchor::keyspace("cluster/node"))});
    return outcome(load_config(space, source_stack{std::move(lower)..., runtime_source({{"cluster/node[0]/label", "new"}})}));
}

const std::string flat_layer_won = "loaded cluster/server/name=primary cluster/server/route[0]/port=20 cluster/server/route[1]/port=11";
const std::string server_won     = "loaded cluster/server/name=primary cluster/server/route[0]/port=10";
const std::string label_won      = "loaded cluster/node[0]/label=new";

}

// A higher layer replaces the innermost instance it addresses, whole (docs/keyed-composition.md, "Primary-keyed containers
// without a merge mode").
TEST_CASE("a flat layer replaces an instance of the selected strain whole", "[strain]")
{
    REQUIRE(flat_layer_over_server(server_shape::strain) == flat_layer_won);
}

TEST_CASE("a flat layer replaces an instance of a plain server whole", "[strain]")
{
    REQUIRE(flat_layer_over_server(server_shape::plain) == flat_layer_won);
}

TEST_CASE("an instance of the selected strain replaces a lower flat instance whole", "[strain]")
{
    REQUIRE(server_over_flat_layer(server_shape::strain) == server_won);
}

TEST_CASE("an instance of a plain server replaces a lower flat instance whole", "[strain]")
{
    REQUIRE(server_over_flat_layer(server_shape::plain) == server_won);
}

TEST_CASE("a lower ordinal override never enters a replaced instance", "[strain]")
{
    REQUIRE(label_over(runtime_source({{"cluster/node[0]/label", "base"}}), argv_source(std::vector<std::string>{"--cluster-node-0-port=99"})) == label_won);
}

TEST_CASE("a lower indexed field never enters a replaced instance", "[strain]")
{
    REQUIRE(label_over(runtime_source({{"cluster/node[0]/label", "base"}, {"cluster/node[0]/port", "99"}})) == label_won);
}
