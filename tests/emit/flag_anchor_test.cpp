#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/argv_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/keyspace/key_path.h"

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

using values = std::vector<std::pair<std::string, std::string>>;

config_space route_space()
{
    return sealed_space({element("cluster", anchor::root()), repeated_element("node", anchor::keyspace("cluster")),
                         repeated_element("way", anchor::keyspace("cluster/node")), element("via", anchor::keyspace("cluster/node/way"))});
}

config_space server_space()
{
    const anchor server = anchor::keyspace("cluster/server");
    return sealed_space({element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server),
                         element("host", server)});
}

config loaded(const config_space &space, const values &content)
{
    load_result result = load_values(space, content);
    REQUIRE(result);
    return std::move(result).value();
}

key_path anchor_of(const std::string &anchored_at) { return anchored_at.empty() ? key_path{} : key_path::parse(anchored_at).value(); }

expected<std::string, error> flags_beneath(const std::string &anchored_at, const config &from)
{
    return argv::render_document(from, {}, anchor_of(anchored_at));
}

argv_source anchored_flags(const config_space &space, const std::string &anchored_at, const expected<std::string, error> &rendered)
{
    REQUIRE(rendered);
    std::vector<std::string> lines;
    std::istringstream       input(*rendered);
    for(std::string line; std::getline(input, line);)
        lines.push_back(line);
    argv_source flags(lines);
    flags.anchor_at(anchor_of(anchored_at)).recognize_with(recognizer_of(space));
    return flags;
}

// The base holds the same paths with other values, so an artifact that is ignored does not pass for one that replays.
std::string replayed(const config_space &space, const std::string &anchored_at, const values &content)
{
    values base;
    for(const auto &[path, value] : content)
        base.emplace_back(path, "old");
    return outcome_with_reason(load_config(space, source_stack{runtime_source(base), anchored_flags(space, anchored_at, flags_beneath(anchored_at, loaded(space, content)))}));
}

// Over the values that gave the configuration, with the server `a` selected.
std::string replayed_on_its_base(const config_space &space, const std::string &anchored_at, const values &base)
{
    const load_options select_a{.selection = "a"};
    const load_result  original = load_values(space, base, select_a);
    REQUIRE(original);
    return outcome_with_reason(load_config(space, source_stack{runtime_source(base), anchored_flags(space, anchored_at, flags_beneath(anchored_at, *original))}, select_a));
}

void check_refused(const std::string &anchored_at, const config &from, const std::string &segment, const std::string &key)
{
    const auto rendered = flags_beneath(anchored_at, from);
    REQUIRE_FALSE(rendered);
    CHECK(rendered.error().code == errc::malformed_source);
    CHECK(rendered.error().message == "argv render: beneath the anchor '" + anchored_at + "' no flag can name '" + segment + "' of key '" + key + "'; give the anchor that ordinal or place it further up");
}

const values ways{{"cluster/node[0]/way[0]/via", "a"}, {"cluster/node[0]/way[1]/via", "b"}};

}

TEST_CASE("an anchor replays while it leaves at most its own last ordinal to the flags", "[emit][argv][anchor]")
{
    const config_space space    = route_space();
    const std::string  original = outcome(load_values(space, ways));
    REQUIRE(original == "loaded cluster/node[0]/way[0]/via=a cluster/node[0]/way[1]/via=b");
    for(const std::string anchored_at : {"cluster", "cluster/node", "cluster/node[0]", "cluster/node[0]/way"})
        CHECK(replayed(space, anchored_at, ways) == original);
    CHECK(replayed(space, "cluster/node[0]/way[1]", {ways[1]}) == "loaded cluster/node[0]/way[1]/via=b");
}

TEST_CASE("an anchor with an ordinal replays onto an instance that holds more than the anchored part", "[emit][argv][anchor]")
{
    const anchor       node  = anchor::keyspace("cluster/node");
    const config_space space = sealed_space({element("cluster", anchor::root()), repeated_element("node", anchor::keyspace("cluster")), element("label", node),
                                             repeated_element("tag", node), element("box", node), element("v", anchor::keyspace("cluster/node/box"))});
    const values       content{{"cluster/node[0]/box/v", "1"}, {"cluster/node[0]/label", "L"}, {"cluster/node[0]/tag[0]", "x"}, {"cluster/node[1]/label", "M"}};
    const config       original = loaded(space, content);
    for(const std::string anchored_at : {"cluster", "cluster/node", "cluster/node[0]", "cluster/node[0]/box", "cluster/node[1]"})
    {
        CAPTURE(anchored_at);
        const load_result replay = load_config(space, source_stack{runtime_source(content), anchored_flags(space, anchored_at, flags_beneath(anchored_at, original))});
        CHECK(outcome_with_reason(replay) == outcome(load_result(original)));
    }
}

TEST_CASE("an anchor over an ordinal above its last segment has no flags", "[emit][argv][anchor]")
{
    const config from = loaded(route_space(), ways);
    check_refused("cluster/node/way", from, "node[0]", "cluster/node[0]/way[0]/via");
    check_refused("cluster/node/way[1]", from, "node[0]", "cluster/node[0]/way[1]/via");
}

TEST_CASE("the anchor of a keyed container has flags only without an ordinal", "[emit][argv][anchor]")
{
    const config_space space = server_space();
    const values       first{{"cluster/server[0]/host", "h"}};
    check_refused("cluster/server", loaded(space, first), "server[0]", "cluster/server[0]/host");
    CHECK(flags_beneath("cluster/server[0]", loaded(space, first)).value() == "--host=h\n");
    CHECK(replayed(space, "cluster/server[0]", first) == "loaded cluster/server[0]/host=h");
    CHECK(replayed(space, "cluster", first) == "loaded cluster/server[0]/host=h");
    const values selected{{"cluster/server/host", "h"}};
    CHECK(flags_beneath("cluster/server", loaded(space, selected)).value() == "--host=h\n");
    CHECK(replayed(space, "cluster/server", selected) == "loaded cluster/server/host=h");
}

// docs/cli-grammar.md, "Flat replay and repeated anchors".
TEST_CASE("an anchor that leaves the key out leaves a unique value to every instance", "[emit][argv][anchor]")
{
    const anchor       server = anchor::keyspace("cluster/server");
    const config_space space  = sealed_space({element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server),
                                              element("auth", server), unique_element("user", anchor::keyspace("cluster/server/auth"))});
    const values       base{{"cluster/server/a/auth/user", "ua"}, {"cluster/server/b/auth/user", "ub"}};
    CHECK(replayed_on_its_base(space, "cluster/server", base) == "loaded cluster/server/auth/user=ua cluster/server/name=a");
    CHECK(replayed_on_its_base(space, "cluster/server/auth", base) == "layering_violation: unique field 'auth/user' in container 'cluster/server' has duplicate value 'ua' across instances: 'a', 'b'");
}

// docs/cli-grammar.md, "Flat replay and repeated anchors".
TEST_CASE("an anchor that leaves out a value with a reference to the added key changes that value", "[emit][argv][anchor]")
{
    const anchor       server = anchor::keyspace("cluster/server");
    const config_space space  = sealed_space({element("cluster", anchor::root()), element("label", anchor::keyspace("cluster")), element("server", anchor::keyspace("cluster")),
                                              primary_key_element("name", server), element("host", server)});
    const values       base{{"cluster/label", R"(${rel:server/name ?? "none"})"}, {"cluster/server/a/host", "h"}};
    REQUIRE(outcome(load_values(space, base, {.selection = "a"})) == "loaded cluster/label=none cluster/server/host=h");
    CHECK(replayed_on_its_base(space, "cluster/server", base) == "loaded cluster/label=a cluster/server/host=h cluster/server/name=a");
    for(const std::string anchored_at : {"", "cluster"})
        CHECK(replayed_on_its_base(space, anchored_at, base) == "loaded cluster/label=none cluster/server/host=h cluster/server/name=a");
}
