#include "argv/plain_ordinal_test_support.h"

#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/argv/argv_source.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::plain_ordinal_test;

namespace {

const values nodes{{"tag[0]", "r"}, {"node[0]/label", "L"}, {"node[0]/port", "1"}, {"node[1]/port", "2"}, {"node[1]/way[0]/via", "v"}};

// cluster / {tag[], node[] / {label, port, via, tag[], way[] / via}, server (keyed by name) / {host, port}}
config_space flag_space()
{
    const anchor cluster = anchor::keyspace("cluster");
    const anchor node    = anchor::keyspace("cluster/node");
    const anchor server  = anchor::keyspace("cluster/server");
    return known_failing::sealed_space({element("cluster", anchor::root()), repeated_element("tag", cluster), repeated_element("node", cluster), element("label", node), element("port", node),
                                        element("via", node), repeated_element("tag", node), repeated_element("way", node), element("via", anchor::keyspace("cluster/node/way")),
                                        element("server", cluster), primary_key_element("name", server), element("host", server), element("port", server)});
}

config_space path_space()
{
    config_space_builder builder;
    REQUIRE(builder.register_schema("cluster/x/y"));
    return builder_result_test::built(builder);
}

source_handle flag_layer(const config_space &space, const std::string &flag, bool recognized)
{
    argv_source flags(std::vector<std::string>{flag});
    if(recognized)
        flags.recognize_with(recognizer_of(space));
    return source_handle(std::move(flags));
}

std::string over(const config_space &space, const values &base, const std::string &flag, bool recognized)
{
    return loaded(space, {}, runtime_layer(base), flag_layer(space, flag, recognized));
}

void check_accepted(const values &base, const std::string &flag, const std::string &expected)
{
    const config_space space = flag_space();
    CAPTURE(flag);
    CHECK(over(space, base, flag, true) == expected);
    CHECK(over(space, base, flag, false) == expected);
}

std::string without_recognizer(const std::string &ordinal)
{
    return over(flag_space(), nodes, "--cluster-node-" + ordinal + "-port=90", false);
}

void check_unknown(const config_space &space, const std::string &flag, const std::string &key)
{
    const load_result result = load_config(space, source_stack{flag_layer(space, flag + "=x", true)}, {});
    CAPTURE(flag);
    REQUIRE_FALSE(result);
    CHECK(result.error().code == errc::schema_violation);
    CHECK(result.error().message.find("unknown CLI flag '" + flag + "=x' maps to undeclared key '" + key + "'") != std::string::npos);
}

}

TEST_CASE("a flag with a bracket on a container adds an instance or replaces one whole", "[argv][ordinal]")
{
    check_accepted(nodes, "--cluster-node[0]-port=9", "loaded node[0]/port=9 node[1]/port=2 node[1]/way[0]/via=v tag[0]=r");
    check_accepted(nodes, "--cluster-node[5]-port=1", "loaded node[0]/label=L node[0]/port=1 node[1]/port=2 node[1]/way[0]/via=v node[5]/port=1 tag[0]=r");
}

TEST_CASE("a flag with a bracket gives an element of a list", "[argv][ordinal][leaf_list]")
{
    check_accepted(nodes, "--cluster-tag[0]=a", "loaded node[0]/label=L node[0]/port=1 node[1]/port=2 node[1]/way[0]/via=v tag[0]=a");
    check_accepted(nodes, "--cluster-node-0-tag[0]=a", "loaded node[0]/label=L node[0]/port=1 node[0]/tag[0]=a node[1]/port=2 node[1]/way[0]/via=v tag[0]=r");
    check_accepted(nodes, "--cluster-node[0]-tag[0]=a", "loaded node[0]/label=L node[0]/port=1 node[0]/tag[0]=a node[1]/port=2 node[1]/way[0]/via=v tag[0]=r");
}

TEST_CASE("a flag may mix brackets and plain ordinals", "[argv][ordinal]")
{
    check_accepted(nodes, "--cluster-node[1]-way-0-via=x", "loaded node[0]/label=L node[0]/port=1 node[1]/port=2 node[1]/way[0]/via=x tag[0]=r");
    check_accepted(nodes, "--cluster-node-1-way[0]-via=x", "loaded node[0]/label=L node[0]/port=1 node[1]/port=2 node[1]/way[0]/via=x tag[0]=r");
}

TEST_CASE("a flag with a bracket names a keyed instance by its ordinal", "[argv][ordinal]")
{
    check_accepted({{"server[0]/host", "f"}, {"server[0]/port", "1"}, {"server[1]/host", "g"}}, "--cluster-server[0]-host=h", "loaded server[0]/host=h server[0]/port=1 server[1]/host=g");
}

TEST_CASE("a flag with plain ordinals alone overrides a field", "[argv][ordinal]")
{
    check_accepted(nodes, "--cluster-node-0-port=9", "loaded node[0]/label=L node[0]/port=9 node[1]/port=2 node[1]/way[0]/via=v tag[0]=r");
    check_accepted(nodes, "--cluster-node-1-way-0-via=x", "loaded node[0]/label=L node[0]/port=1 node[1]/port=2 node[1]/way[0]/via=x tag[0]=r");
}

TEST_CASE("a flag with a bracket on an element that does not repeat is unknown", "[argv][ordinal]")
{
    check_unknown(flag_space(), "--cluster[0]-tag", "cluster[0]/tag");
    check_unknown(flag_space(), "--cluster-node[0]-label[0]", "cluster/node[0]/label[0]");
}

TEST_CASE("a flag with a plain ordinal on a list or behind another ordinal is unknown", "[argv][ordinal]")
{
    check_unknown(flag_space(), "--cluster-tag-0", "cluster/tag/0");
    check_unknown(flag_space(), "--cluster-node-0-0-via", "cluster/node/0/0/via");
    check_unknown(flag_space(), "--cluster-node[0]-0-via", "cluster/node[0]/0/via");
}

TEST_CASE("a flag for a node that only a deeper path implies is unknown", "[argv][ordinal]")
{
    const config_space space = path_space();
    check_unknown(space, "--cluster-x", "cluster/x");
    check_unknown(space, "--cluster-x[0]-y", "cluster/x[0]/y");
    CHECK(over(space, {}, "--cluster-x-y=1", true) == "loaded x/y=1");
}

TEST_CASE("a flag with a leading zero in a plain ordinal is unknown", "[argv][ordinal]")
{
    check_unknown(flag_space(), "--cluster-node-00-port", "cluster/node/00/port");
    check_unknown(flag_space(), "--cluster-node-01-port", "cluster/node/01/port");
    check_unknown(flag_space(), "--cluster-node-1-way-00-via", "cluster/node/1/way/00/via");
}

TEST_CASE("a plain ordinal with a leading zero is refused from every source", "[argv][ordinal]")
{
    const std::string source = "malformed_source: source 'stack[1]': malformed key path 'cluster/node/";
    CHECK(without_recognizer("00") == source + "00/port': CLI ordinal segment '00' has a leading zero");
    CHECK(without_recognizer("01") == source + "01/port': CLI ordinal segment '01' has a leading zero");
    CHECK(without_recognizer("0000000000000000000") == source + "0000000000000000000/port': CLI ordinal segment '0000000000000000000' is above the maximum ordinal 4294967295");
    CHECK(loaded(flag_space(), {}, runtime_layer(nodes), runtime_layer({{"node/00/port", "90"}})) == source + "00/port': CLI ordinal segment '00' has a leading zero");
}
