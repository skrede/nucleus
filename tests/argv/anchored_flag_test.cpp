#include "argv/anchored_flag_test_support.h"

#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/argv/argv_emitter.h"

#include "nucleus/completion/completion.h"

#include "nucleus/keyspace/key_path.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>

using namespace nucleus;
using namespace nucleus::anchored_flag_test;

namespace {

struct anchored_row
{
    std::string anchored_at;
    std::string flag;
    std::string from_the_root;
    std::string expected;
};

const values one_node{{"cluster/node[0]/label", "L"}, {"cluster/node[0]/port", "1"}, {"cluster/node[0]/box/v", "1"}, {"cluster/node[0]/way[0]/via", "a"}};

struct counted_flags : host_flags
{
    std::size_t anchor_depth() const { return flags.anchor_depth(); }
};

void check_rows(const values &base, const std::vector<anchored_row> &rows, const load_options &options = {})
{
    const config_space space = cluster_space();
    for(const anchored_row &row : rows)
    {
        CAPTURE(row.anchored_at, row.flag);
        CHECK(loaded(space, options, base, from_root(row.from_the_root)) == row.expected);
        for(const reader by : readers)
        {
            CAPTURE(static_cast<int>(by));
            CHECK(loaded(space, options, base, flags_beneath(space, by, row.anchored_at, {row.flag})) == row.expected);
        }
    }
}

}

// docs/cli-grammar.md, "Ordinal segment rule": the ordinal of an anchor counts as a plain one.
TEST_CASE("a flag beneath an anchor with an ordinal overrides one field of the instance", "[argv][anchor][ordinal]")
{
    check_rows(one_node, {{"cluster/node[0]", "port=9", "cluster-node-0-port=9", "loaded cluster/node[0]/box/v=1 cluster/node[0]/label=L cluster/node[0]/port=9 cluster/node[0]/way[0]/via=a"}, {"cluster/node[0]/box", "v=9", "cluster-node-0-box-v=9", "loaded cluster/node[0]/box/v=9 cluster/node[0]/label=L cluster/node[0]/port=1 cluster/node[0]/way[0]/via=a"}, {"cluster/node[0]", "way-0-via=9", "cluster-node-0-way-0-via=9", "loaded cluster/node[0]/box/v=1 cluster/node[0]/label=L cluster/node[0]/port=1 cluster/node[0]/way[0]/via=9"}, {"cluster/node[0]/way[0]", "cost=9", "cluster-node-0-way-0-cost=9", "loaded cluster/node[0]/box/v=1 cluster/node[0]/label=L cluster/node[0]/port=1 cluster/node[0]/way[0]/cost=9 cluster/node[0]/way[0]/via=a"}});
}

TEST_CASE("a flag beneath an anchor whose ordinal no instance has is refused", "[argv][anchor][ordinal]")
{
    check_rows(one_node, {{"cluster/node[5]", "port=9", "cluster-node-5-port=9", "schema_violation: argv ordinal 5 for 'cluster/node' is out of range: 1 instance(s) exist; out of range"}, {"cluster/node[0]/way[1]", "via=9", "cluster-node-0-way-1-via=9", "schema_violation: argv ordinal 1 for 'cluster/node[0]/way' is out of range: 1 instance(s) exist; out of range"}});
}

TEST_CASE("a flag beneath a nested anchor keeps the lists of the instance around it", "[argv][anchor][ordinal]")
{
    check_rows({{"cluster/node[0]/label", "L"}, {"cluster/node[0]/tag[0]", "x"}, {"cluster/node[0]/box/v", "1"}},
               {{"cluster/node[0]/box", "v=2", "cluster-node-0-box-v=2", "loaded cluster/node[0]/box/v=2 cluster/node[0]/label=L cluster/node[0]/tag[0]=x"}});
}

TEST_CASE("an anchored ordinal counts the nodes of the selected server as they load", "[argv][anchor][ordinal]")
{
    check_rows({{"cluster/server/a/node[2]/label", "L"}, {"cluster/server/a/node[2]/x", "1"}},
               {{"cluster/server/node[0]", "label=M", "cluster-server-node-0-label=M", "loaded cluster/server/node[0]/label=M cluster/server/node[0]/x=1"},
                {"cluster/server/node[2]", "label=M", "cluster-server-node-2-label=M",
                 "schema_violation: argv ordinal 2 for 'cluster/server/node' is out of range: 1 instance(s) exist; out of range"}},
               {.selection = "a"});
}

// A plain ordinal counts the nodes as the selected server loads them, which is at a path without the key.
TEST_CASE("an anchored ordinal behind the key of a server finds no node, as a plain one", "[argv][anchor][ordinal]")
{
    const config_space space = cluster_space();
    const load_options select_a{.selection = "a"};
    const values       base{{"cluster/server/a/node[0]/label", "L"}};
    const std::string  refusal = "schema_violation: argv ordinal 0 for 'cluster/server/a/node' is out of range: 0 instance(s) exist; out of range";
    CHECK(loaded(space, select_a, base, from_root("cluster-server-a-node-0-x=1")) == refusal);
    for(const reader by : {reader::argv, reader::multispace})
        CHECK(loaded(space, select_a, base, flags_beneath(space, by, "cluster/server/a/node[0]", {"x=1"})) == refusal);
    CHECK(loaded(space, select_a, base, flags_beneath(space, reader::recognizing_argv, "cluster/server/a/node[0]", {"x=1"})) ==
          "schema_violation: source 'stack[1]': unknown CLI flag '--x=1' maps to undeclared key 'cluster/server/a/node[0]/x'");
}

TEST_CASE("behind an anchored ordinal a list and a bracket mean what they mean behind a plain one", "[argv][anchor][ordinal]")
{
    const std::string whole_list = "loaded cluster/node[0]/label=L cluster/node[0]/tag[0]=y cluster/node[0]/way[0]/cost=3 cluster/node[0]/way[0]/via=a";
    check_rows({{"cluster/node[0]/label", "L"}, {"cluster/node[0]/tag[0]", "x"}, {"cluster/node[0]/tag[1]", "z"}, {"cluster/node[0]/way[0]/via", "a"}, {"cluster/node[0]/way[0]/cost", "3"}},
               {{"cluster/node[0]", "tag=y", "cluster-node-0-tag=y", whole_list},
                {"cluster/node[0]", "tag[0]=y", "cluster-node-0-tag[0]=y", whole_list},
                {"cluster/node[0]", "way[0]-cost=4", "cluster-node-0-way[0]-cost=4",
                 "loaded cluster/node[0]/label=L cluster/node[0]/tag[0]=x cluster/node[0]/tag[1]=z cluster/node[0]/way[0]/cost=4 cluster/node[0]/way[0]/via=a"}});
}

TEST_CASE("an anchor beneath a server named by ordinal keeps the other fields of the node", "[argv][anchor][ordinal]")
{
    const values      base{{"cluster/server[0]/node[0]/x", "1"}, {"cluster/server[0]/node[0]/label", "L"}};
    const std::string anchored_at = "cluster/server[0]/node[0]";
    check_rows(base, {{anchored_at, "label=M", "cluster-server[0]-node-0-label=M", "loaded cluster/server[0]/node[0]/label=M cluster/server[0]/node[0]/x=1"}});

    const config_space space    = cluster_space();
    const load_result  original = known_failing::load_values(space, base);
    REQUIRE(original);
    const auto rendered = argv::render_document(*original, {}, key_path::parse(anchored_at).value());
    REQUIRE(rendered);
    CHECK(*rendered == "--label=L\n--x=1\n");
    for(const reader by : readers)
        CHECK(loaded(space, {}, base, flags_beneath(space, by, anchored_at, {"label=L", "x=1"})) == outcome_with_reason(original));
}

TEST_CASE("an anchored argv source that is a document overrides one field", "[argv][anchor][ordinal][document]")
{
    const config_space space = cluster_space();
    const auto         over  = [&space](const std::string &anchored_at)
    {
        load_options options;
        options.document_paths = {"base", "flags"};
        options.make_document  = [&](const std::string &path)
        { return path == "base" ? source_handle(runtime_source(one_node)) : flags_beneath(space, reader::argv, anchored_at, {"port=9"}); };
        return outcome_with_reason(load_config(space, source_stack{}, options));
    };
    CHECK(over("cluster/node[0]") == "loaded cluster/node[0]/box/v=1 cluster/node[0]/label=L cluster/node[0]/port=9 cluster/node[0]/way[0]/via=a");
    CHECK(over("cluster/node[5]") == "schema_violation: argv ordinal 5 for 'cluster/node' is out of range: 1 instance(s) exist; out of range");
}

TEST_CASE("a source of the host's own that wraps an anchored argv source names the instance", "[argv][anchor][ordinal]")
{
    const config_space space = cluster_space();
    CHECK(loaded(space, {}, one_node, source_handle(wrapped("cluster/node[0]", "port=9"))) == "loaded cluster/node[0]/port=9");
    CHECK(loaded(space, {}, {{"cluster/node[0]/port", "1"}}, source_handle(wrapped("cluster/node[1]", "port=9"))) == "loaded cluster/node[0]/port=1 cluster/node[1]/port=9");
}

// docs/api-extending.md, "Optional affordances"
TEST_CASE("a source that hands on the anchor depth of the argv source it wraps overrides one field", "[argv][anchor][ordinal]")
{
    const config_space space = cluster_space();
    const values       base{{"cluster/node[0]/label", "L"}, {"cluster/node[0]/port", "1"}};
    const std::string  changed = "loaded cluster/node[0]/label=L cluster/node[0]/port=9";
    CHECK(loaded(space, {}, base, source_handle(counted_flags{wrapped("cluster/node[0]", "port=9")})) == changed);
    CHECK(loaded(space, {}, base, source_handle(counted_flags{{argv_source({"--cluster-node-0-port=9"})}})) == changed);
    CHECK(loaded(space, {}, base, source_handle(host_flags{argv_source({"--cluster-node-0-port=9"})})) == "loaded cluster/node[0]/port=9");
}

// docs/cli-grammar.md, "Ordinal segment rule": an anchor takes its ordinal in brackets.
TEST_CASE("an anchor with a plain ordinal is read by the source and selects nothing elsewhere", "[argv][anchor][ordinal]")
{
    const config_space space = cluster_space();
    const key_path     plain = key_path::parse("cluster/node/0").value();
    const values       base{{"cluster/node[0]/label", "L"}, {"cluster/node[0]/port", "1"}};
    for(const reader by : readers)
        CHECK(loaded(space, {}, base, flags_beneath(space, by, plain.str(), {"port=9"})) == "loaded cluster/node[0]/label=L cluster/node[0]/port=9");

    const load_result original = known_failing::load_values(space, base);
    REQUIRE(original);
    const auto document = argv::render_document(*original, {}, plain);
    REQUIRE(document);
    CHECK(document->empty());
    const auto text = argv::render_template(space, {}, plain);
    REQUIRE(text);
    CHECK(text->empty());
    const auto script = space.generate_completion(shell::bash, "myapp", {}, plain);
    REQUIRE(script);
    CHECK(script->find("--port") == std::string::npos);
    CHECK(space.generate_help("myapp", {}, plain).find("--port") == std::string::npos);
}
