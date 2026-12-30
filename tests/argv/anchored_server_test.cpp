#include "argv/anchored_flag_test_support.h"

#include "nucleus/capability.h"
#include "nucleus/config_space.h"

#include "nucleus/argv/argv_emitter.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/config_source.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <sstream>

using namespace nucleus;
using namespace nucleus::anchored_flag_test;

namespace {

const values      two_servers{{"cluster/server[0]/host", "a"}, {"cluster/server[0]/port", "1"}, {"cluster/server[1]/host", "b"}};
const std::string two_loaded = "loaded cluster/server[0]/host=a cluster/server[0]/port=1 cluster/server[1]/host=b";

std::string out_of_range(std::size_t existing)
{
    return "schema_violation: argv ordinal 7 for 'cluster/server' is out of range: " + std::to_string(existing) + " instance(s) exist; out of range";
}

struct empty_tls
{
    static capability_descriptor capabilities() { return runtime_source::capabilities(); }

    static config_source_result pull()
    {
        config_source_batch batch;
        batch.entries.push_back(make_entry("cluster/server[7]/tls", value::empty_element(), capabilities()));
        return batch;
    }
};

}

// The container with the primary key has no plain ordinal: `cluster/server/0` reads the digit as a key.
TEST_CASE("a flag beneath a server that an anchor names by ordinal keeps its other fields", "[argv][anchor][ordinal]")
{
    const config_space space = cluster_space();
    for(const reader by : readers)
    {
        CAPTURE(static_cast<int>(by));
        CHECK(loaded(space, {}, two_servers, flags_beneath(space, by, "cluster/server[0]", {"host=v"})) ==
              "loaded cluster/server[0]/host=v cluster/server[0]/port=1 cluster/server[1]/host=b");
        CHECK(loaded(space, {}, two_servers, flags_beneath(space, by, "cluster/server[1]", {"port=9"})) ==
              "loaded cluster/server[0]/host=a cluster/server[0]/port=1 cluster/server[1]/host=b cluster/server[1]/port=9");
    }
}

TEST_CASE("a flag beneath a server that no lower layer holds is refused", "[argv][anchor][ordinal]")
{
    const config_space space = cluster_space();
    for(const reader by : readers)
    {
        CAPTURE(static_cast<int>(by));
        CHECK(loaded(space, {}, two_servers, flags_beneath(space, by, "cluster/server[7]", {"port=9"})) == out_of_range(2));
        CHECK(loaded(space, {}, two_servers, flags_beneath(space, by, "cluster/server[7]", {"port=9", "host=v"})) == out_of_range(2));
        CHECK(loaded(space, {}, two_servers, flags_beneath(space, by, "cluster/server[7]/node[0]", {"label=M"})) == out_of_range(2));
        CHECK(loaded(space, {}, {{"cluster/node[0]/port", "1"}}, flags_beneath(space, by, "cluster/server[7]", {"port=9"})) == out_of_range(0));
        CHECK(loaded(space, {}, {{"cluster/server/host", "h"}}, flags_beneath(space, by, "cluster/server[7]", {"port=9"})) == out_of_range(0));
    }
}

TEST_CASE("a bracket that a flag spells itself still adds the server", "[argv][anchor][ordinal]")
{
    const config_space space = cluster_space();
    const std::string  added = two_loaded + " cluster/server[7]/port=9";
    CHECK(loaded(space, {}, two_servers, from_root("cluster-server[7]-port=9")) == added);
    for(const reader by : readers)
        CHECK(loaded(space, {}, two_servers, flags_beneath(space, by, "cluster", {"server[7]-port=9"})) == added);
    CHECK(loaded(space, {}, two_servers, source_handle(wrapped("cluster/server[7]", "port=9"))) == added);
}

TEST_CASE("a lower argv layer holds the server that it adds, a higher one does not", "[argv][anchor][ordinal]")
{
    const config_space space   = cluster_space();
    const auto         beneath = [&space]
    { return flags_beneath(space, reader::argv, "cluster/server[7]", {"port=9"}); };
    CHECK(loaded(space, {}, two_servers, from_root("cluster-server[7]-host=h"), beneath()) == two_loaded + " cluster/server[7]/host=h cluster/server[7]/port=9");
    CHECK(loaded(space, {}, two_servers, beneath(), from_root("cluster-server[7]-host=h")) == out_of_range(2));
}

TEST_CASE("a server of which a lower layer holds only an empty element exists", "[argv][anchor][ordinal]")
{
    const config_space space = cluster_space();
    CHECK(loaded(space, {}, two_servers, source_handle(empty_tls{}), flags_beneath(space, reader::argv, "cluster/server[7]", {"port=9"})) == two_loaded + " cluster/server[7]/port=9");
}

TEST_CASE("an anchored argv source that is a document needs the server in a lower one", "[argv][anchor][ordinal][document]")
{
    const config_space space = cluster_space();
    const auto         over  = [&space](const std::string &anchored_at)
    {
        load_options options;
        options.document_paths = {"base", "flags"};
        options.make_document  = [&](const std::string &path)
        { return path == "base" ? source_handle(runtime_source(two_servers)) : flags_beneath(space, reader::argv, anchored_at, {"port=9"}); };
        return outcome_with_reason(load_config(space, source_stack{}, options));
    };
    CHECK(over("cluster/server[0]") == "loaded cluster/server[0]/host=a cluster/server[0]/port=9 cluster/server[1]/host=b");
    CHECK(over("cluster/server[7]") == out_of_range(2));
}

TEST_CASE("a server named by ordinal beside servers named by key is refused for its name", "[argv][anchor][ordinal]")
{
    const config_space space = cluster_space();
    CHECK(loaded(space, {.selection = "a"}, {{"cluster/server/a/host", "h"}}, flags_beneath(space, reader::argv, "cluster/server[7]", {"port=9"})) ==
          "schema_violation: schema validation failed:\n  - path 'cluster/server[7]/port' names an instance of 'cluster/server' by ordinal, and "
          "'cluster/server/a/host' names one by its key: a load names them all one way");
}

TEST_CASE("flags rendered beneath each server replay over their base", "[argv][anchor][ordinal]")
{
    const config_space space    = cluster_space();
    const load_result  original = known_failing::load_values(space, two_servers);
    REQUIRE(original);
    for(const std::string anchored_at : {"cluster/server[0]", "cluster/server[1]"})
    {
        const auto rendered = argv::render_document(*original, {}, key_path::parse(anchored_at).value());
        REQUIRE(rendered);
        std::vector<std::string> flags;
        std::istringstream       input(*rendered);
        for(std::string line; std::getline(input, line);)
            flags.push_back(line.substr(2));
        for(const reader by : readers)
            CHECK(loaded(space, {}, two_servers, flags_beneath(space, by, anchored_at, flags)) == two_loaded);
    }
}
