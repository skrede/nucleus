#include "known_failing/strain/strain_test_support.h"

#include "known_failing/load_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/argv_emitter.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <sstream>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

runtime_source base_layer(server_shape shape)
{
    const std::string server = server_path(shape);
    return runtime_source({{server + "/name", "primary"}, {server + "/port", "80"}});
}

// The flags the loaded base renders to, with the name of the server exchanged.
std::vector<std::string> rendered_flags(server_shape shape, const std::string &name)
{
    const load_result base = load_config(server_space(shape), source_stack{base_layer(shape)});
    REQUIRE(base);
    const auto rendered = argv::render_document(*base);
    REQUIRE(rendered);
    std::vector<std::string> flags;
    std::istringstream       lines(*rendered);
    for(std::string line; std::getline(lines, line);)
        flags.push_back(line == "--cluster-server-name=primary" ? "--cluster-server-name=" + name : line);
    return flags;
}

std::string replayed(server_shape shape, const std::string &name)
{
    const config_space space = server_space(shape);
    argv_source        flags(rendered_flags(shape, name));
    flags.recognize_with(recognizer_of(space));
    const load_result result = load_config(space, source_stack{base_layer(shape), std::move(flags)});
    return result ? outcome(result) : outcome(result) + ": " + result.error().message;
}

}

TEST_CASE("the argv artifact of a keyed configuration replays over its base", "[known_failing][strain][!shouldfail]")
{
    REQUIRE(replayed(server_shape::strain, "primary") == "loaded cluster/server/name=primary cluster/server/port=80");
}

TEST_CASE("the argv artifact of a plain configuration replays over its base", "[strain]")
{
    REQUIRE(replayed(server_shape::plain, "primary") == "loaded cluster/server/name=primary cluster/server/port=80");
    REQUIRE(replayed(server_shape::plain, "other") == "loaded cluster/server/name=other cluster/server/port=80");
}

TEST_CASE("an argv artifact that names another strain is refused over its base", "[strain]")
{
    REQUIRE(replayed(server_shape::strain, "other").starts_with("layering_violation: identity field 'cluster/server/name' is read-only"));
}
