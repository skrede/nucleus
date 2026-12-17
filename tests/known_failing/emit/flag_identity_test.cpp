#include "known_failing/load_test_support.h"

#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/argv_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

std::string rendered(const std::string &left, const std::string &right)
{
    const auto loaded = config::from_values({{left, "1"}, {right, "2"}});
    REQUIRE(loaded);
    return argv::render_document(*loaded).value_or("refused");
}

load_result loaded_with(const std::string &flag)
{
    const config_space space = sealed_space({element("cluster", anchor::root()),
                                             repeated_element("node", anchor::keyspace("cluster")),
                                             element("port", anchor::keyspace("cluster/node"))});
    runtime_source     base({{"cluster/node[0]/port", "80"}, {"cluster/node[1]/port", "81"}});
    argv_source        flags(std::vector<std::string>{flag});
    flags.recognize_with(recognizer_of(space));
    return load_config(space, source_stack{std::move(base), std::move(flags)});
}

std::string judged(const load_result &result)
{
    return result ? outcome(result) : "refused";
}

}

TEST_CASE("two key paths never render one flag", "[known_failing][emit][!shouldfail]")
{
    const std::vector<std::string> artifacts{rendered("server/2/port", "server[2]/port"),
                                             rendered("cluster/node/1/port", "cluster/node[1]/port")};
    REQUIRE(artifacts == std::vector<std::string>{"refused", "refused"});
}

TEST_CASE("two instances of a container render two flags", "[emit]")
{
    REQUIRE(rendered("server[1]/port", "server[2]/port") == "--server-1-port=1\n--server-2-port=2\n");
    REQUIRE(rendered("cluster/node[0]/port", "cluster/node[1]/port") == "--cluster-node-0-port=1\n--cluster-node-1-port=2\n");
}

TEST_CASE("an argv ordinal with leading zeros is refused", "[known_failing][emit][!shouldfail]")
{
    const std::vector<std::string> outcomes{judged(loaded_with("--cluster-node-00-port=90")), judged(loaded_with("--cluster-node-01-port=90"))};
    REQUIRE(outcomes == std::vector<std::string>{"refused", "refused"});
}

TEST_CASE("an argv ordinal without leading zeros loads and a bracketed one with them is refused", "[emit]")
{
    REQUIRE(judged(loaded_with("--cluster-node-0-port=90")) == "loaded cluster/node[0]/port=90 cluster/node[1]/port=81");
    REQUIRE(judged(loaded_with("--cluster-node-1-port=90")) == "loaded cluster/node[0]/port=80 cluster/node[1]/port=90");
    const load_result bracketed = loaded_with("--cluster-node[01]-port=90");
    REQUIRE_FALSE(bracketed);
    REQUIRE(bracketed.error().message.find("malformed indexed segment 'node[01]'") != std::string::npos);
}
