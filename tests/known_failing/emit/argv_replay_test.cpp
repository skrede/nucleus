#include "known_failing/load_test_support.h"

#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/env/env_source.h"
#include "nucleus/env/env_emitter.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/argv_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <cstdint>
#include <sstream>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

enum class flat_format : uint8_t
{
    argv,
    env,
};

struct repeated_shape
{
    std::vector<schema_element> elements;
    std::vector<std::string>    paths;
};

repeated_shape root_leaf()
{
    return {{repeated_element("tag", anchor::root())}, {"tag[0]", "tag[1]"}};
}

repeated_shape server_leaf()
{
    return {{element("server", anchor::root()), repeated_element("tag", anchor::keyspace("server"))},
            {"server/tag[0]", "server/tag[1]"}};
}

repeated_shape node_leaf()
{
    return {{element("cluster", anchor::root()),
             repeated_element("node", anchor::keyspace("cluster")),
             repeated_element("tag", anchor::keyspace("cluster/node"))},
            {"cluster/node[0]/tag[0]", "cluster/node[0]/tag[1]"}};
}

repeated_shape node_container()
{
    return {{element("cluster", anchor::root()),
             repeated_element("node", anchor::keyspace("cluster")),
             element("port", anchor::keyspace("cluster/node"))},
            {"cluster/node[0]/port", "cluster/node[1]/port"}};
}

runtime_source numbered_layer(const repeated_shape &shape, const std::string &value)
{
    runtime_source source;
    for(std::size_t i = 0; i < shape.paths.size(); ++i)
        source.set(shape.paths[i], value + std::to_string(i));
    return source;
}

std::vector<std::string> rendered_lines(flat_format format, const config &loaded)
{
    const auto rendered = format == flat_format::argv ? argv::render_document(loaded) : env::render_document(loaded);
    REQUIRE(rendered);
    std::vector<std::string> lines;
    std::istringstream       input(*rendered);
    for(std::string line; std::getline(input, line);)
        lines.push_back(line);
    return lines;
}

source_handle replay_of(flat_format format, const std::vector<std::string> &lines, const config_space &space)
{
    if(format == flat_format::argv)
    {
        argv_source flags(lines);
        flags.recognize_with(recognizer_of(space));
        return source_handle(std::move(flags));
    }
    env_source variables;
    for(const std::string &line : lines)
        variables.set(line.substr(0, line.find('=')), line.substr(line.find('=') + 1));
    return source_handle(std::move(variables));
}

// The base holds the same paths with other values, so an artifact that is ignored does not pass for one that replays.
std::string replayed(flat_format format, const repeated_shape &shape)
{
    const config_space space  = sealed_space(shape.elements);
    const load_result  loaded = load_config(space, source_stack{numbered_layer(shape, "new")});
    REQUIRE(loaded);
    source_stack stack{numbered_layer(shape, "old")};
    stack.push_back(replay_of(format, rendered_lines(format, *loaded), space));
    const load_result result = load_config(space, stack);
    return result ? outcome(result) : outcome(result) + ": " + result.error().message;
}

std::vector<std::string> replayed_leaves(flat_format format)
{
    return {replayed(format, root_leaf()), replayed(format, server_leaf()), replayed(format, node_leaf())};
}

const std::vector<std::string> original_leaves{
        "loaded tag[0]=new0 tag[1]=new1",
        "loaded server/tag[0]=new0 server/tag[1]=new1",
        "loaded cluster/node[0]/tag[0]=new0 cluster/node[0]/tag[1]=new1"};

}

TEST_CASE("the argv artifact of a repeated leaf replays over its base", "[known_failing][emit][!shouldfail]")
{
    REQUIRE(replayed_leaves(flat_format::argv) == original_leaves);
}

TEST_CASE("the environment artifact of a repeated leaf replays over its base", "[emit]")
{
    REQUIRE(replayed_leaves(flat_format::env) == original_leaves);
}

TEST_CASE("the argv artifact of a repeated container replays over its base", "[emit]")
{
    REQUIRE(replayed(flat_format::argv, node_container()) == "loaded cluster/node[0]/port=new0 cluster/node[1]/port=new1");
}
