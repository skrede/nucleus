#include "completion/anchored_flag_test_support.h"

#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/format.h"
#include "nucleus/config_space.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/argv_emitter.h"

#include "nucleus/completion/completion.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/cli_flag.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <vector>
#include <cstddef>
#include <sstream>
#include <utility>
#include <algorithm>

using namespace nucleus;
using namespace nucleus::anchored_flags;

namespace {

const std::set<std::string> containers{"box", "link", "node", "route", "server", "way"};
const std::set<std::string> repeated{"link", "node", "route", "way"};

// cluster / {mode, node[] / {port, tag[], box / v, way[] / via}, server (keyed by name) / {host, link[] / to}, route[] (merged by box/id) / {hop, box / {id, v}}}
config_space cluster_space()
{
    const anchor         cluster = anchor::keyspace("cluster");
    const anchor         node    = anchor::keyspace("cluster/node");
    const anchor         server  = anchor::keyspace("cluster/server");
    const anchor         route   = anchor::keyspace("cluster/route");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("mode", cluster), repeated_element("node", cluster), element("port", node), repeated_element("tag", node), element("box", node),
                                      element("v", anchor::keyspace("cluster/node/box")), repeated_element("way", node), element("via", anchor::keyspace("cluster/node/way")), element("server", cluster),
                                      primary_key_element("name", server), element("host", server), repeated_element("link", server), element("to", anchor::keyspace("cluster/server/link")),
                                      merging(repeated_element("route", cluster), merge_mode::replace_by_key), element("hop", route), element("box", route),
                                      element("id", anchor::keyspace("cluster/route/box")), element("v", anchor::keyspace("cluster/route/box"))})
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_identity_group(identity_group("routes", cluster).members({"route"}).field("box/id")));
    return builder_result_test::built(builder);
}

// The words of completion that name a field: no digit wildcard, and no container, which takes no value.
flags offered_fields(const config_space &space, const std::string &anchored_at)
{
    flags fields = without_slots(offered(space, anchored_at));
    std::erase_if(fields, [](const std::string &flag)
                  { return containers.contains(flag.substr(flag.rfind('-') + 1)); });
    return fields;
}

// The flag with the plain ordinal 0 wherever it names the instance of a repeated container.
std::string filled_in(const std::string &flag, const std::string &anchored_at)
{
    std::istringstream pieces(flag.substr(2));
    std::string        text = repeated.contains(anchored_at.substr(anchored_at.rfind('/') + 1)) ? "--0" : "-";
    for(std::string piece; std::getline(pieces, piece, '-');)
        text += "-" + piece + (repeated.contains(piece) && !pieces.eof() ? "-0" : "");
    return text + "=a";
}

load_result with_template(const config_space &space, const std::string &anchored_at, const flags &fields)
{
    std::vector<std::string> typed;
    for(const std::string &flag : fields)
        typed.push_back(filled_in(flag, anchored_at));
    argv_source source(std::move(typed));
    source.anchor_at(path_of(anchored_at)).recognize_with(recognizer_of(space));
    const std::string                                      server = anchored_at.starts_with("cluster/server[0]") ? "cluster/server[0]/" : "cluster/server/a/";
    const std::vector<std::pair<std::string, std::string>> base{{"cluster/node[0]/port", "1"}, {"cluster/node[0]/way[0]/via", "1"}, {"cluster/node[0]/way[1]/via", "1"}, {server + "host", "1"}, {server + "link[0]/to", "1"}, {"cluster/route[0]/box/id", "1"}};
    return load_config(space, source_stack{runtime_source(base), std::move(source)}, {});
}

// How many keys hold the value that `with_template` gives every flag.
std::size_t filled_keys(const config &loaded)
{
    const std::vector<std::string> keys = loaded.keys();
    return static_cast<std::size_t>(std::ranges::count_if(keys, [&loaded](const std::string &key)
                                                          { return loaded.get(key) == "a"; }));
}

}

TEST_CASE("a template beneath an anchor with ordinals lists the fields beneath them", "[emit][argv][template]")
{
    const config_space                               space = cluster_space();
    const std::vector<std::pair<std::string, flags>> table{{"cluster/node[0]", {"--port", "--tag", "--box-v", "--way-via"}},
                                                           {"cluster/node[0]/way", {"--via"}},
                                                           {"cluster/node[0]/way[1]", {"--via"}},
                                                           {"cluster/node[0]/box", {"--v"}},
                                                           {"cluster/server[0]", {"--name", "--host", "--link-to"}},
                                                           {"cluster/server[0]/link", {"--to"}},
                                                           {"cluster/route/box", {"--id", "--v"}},
                                                           {"cluster/route[0]/box", {"--id", "--v"}}};
    for(const auto &[anchored_at, fields] : table)
    {
        CAPTURE(anchored_at);
        CHECK(listed(space, anchored_at) == fields);
    }
    CHECK(listed(space, "cluster/node") == listed(space, "cluster/node[0]"));
    CHECK(listed(space, "cluster/server") == listed(space, "cluster/server[0]"));
}

TEST_CASE("a template beneath an anchor that leaves an ordinal out is empty", "[emit][argv][template]")
{
    const config_space space = cluster_space();
    for(const std::string anchored_at : {"cluster/node/way", "cluster/node/way[1]", "cluster/node/box", "cluster/node/0"})
    {
        CAPTURE(anchored_at);
        const auto text = argv::render_template(space, {}, path_of(anchored_at));
        REQUIRE(text);
        CHECK(text->empty());
        CHECK(offered(space, anchored_at).empty());
    }
}

TEST_CASE("a template refuses an anchor with an ordinal that selects no instance", "[emit][argv][template]")
{
    const config_space space = cluster_space();
    for(const auto &[anchored_at, named] : {std::pair<std::string, std::string>{"cluster[0]", "cluster"}, {"cluster/node[0]/box[0]", "cluster/node/box"}, {"cluster/node[0]/tag[1]", "cluster/node/tag"}})
    {
        const auto refused = argv::render_template(space, {}, path_of(anchored_at));
        REQUIRE_FALSE(refused);
        CHECK(refused.error().code == errc::malformed_source);
        CHECK(refused.error().message == nucleus::format("argv render: the anchor '{}' carries an ordinal on '{}', which is neither a repeated container nor the one with the primary key", anchored_at, named));
        CHECK_FALSE(space.generate_completion(shell::bash, "myapp", {}, path_of(anchored_at)));
    }
}

TEST_CASE("a template refuses an anchor on a field, with an ordinal above it or without", "[emit][argv][template]")
{
    const config_space space = cluster_space();
    for(const auto &[anchored_at, field] : {std::pair<std::string, std::string>{"cluster/mode", "cluster/mode"}, {"cluster/node[0]/port", "cluster/node/port"}, {"cluster/node/port", "cluster/node/port"}, {"cluster/node/way/via", "cluster/node/way/via"}})
    {
        const auto refused = argv::render_template(space, {}, path_of(anchored_at));
        REQUIRE_FALSE(refused);
        CHECK(refused.error().code == errc::malformed_source);
        CHECK(refused.error().message == nucleus::format("flat render: anchor '{}' selects scalar key '{}'; an anchor must name a structural root", anchored_at, field));
    }
}

TEST_CASE("a template lists the fields that completion offers, and loads once it is filled in", "[emit][argv][template]")
{
    const config_space space = cluster_space();
    for(const std::string anchored_at : {"cluster", "cluster/node", "cluster/node[0]", "cluster/node[0]/box", "cluster/node[0]/way", "cluster/node[0]/way[1]", "cluster/server", "cluster/server/link",
                                         "cluster/server/link[0]", "cluster/server[0]", "cluster/server[0]/link", "cluster/server[0]/link[0]", "cluster/route", "cluster/route/box", "cluster/route[0]", "cluster/route[0]/box"})
    {
        CAPTURE(anchored_at);
        const flags fields = listed(space, anchored_at);
        CHECK(fields == offered_fields(space, anchored_at));
        REQUIRE_FALSE(fields.empty());
        const load_result loaded = with_template(space, anchored_at, fields);
        CHECK(known_failing::outcome_with_reason(loaded).starts_with("loaded "));
        CHECK((loaded ? filled_keys(*loaded) : 0) == fields.size());
    }
}

TEST_CASE("a template refuses a space name that no flag can lead with under the delimiter, as completion does", "[emit][argv][template]")
{
    const config_space space = cluster_space();
    for(const auto &[name, text] : {std::pair<std::string, std::string>{"a-b", "-"}, {"a-", "--"}, {"x.", "."}})
    {
        const cli_delimiter delimiter = cli_delimiter::parse(text).value();
        const auto          refused   = argv::render_template(space, delimiter, {}, name);
        REQUIRE_FALSE(refused);
        CHECK(refused.error().code == errc::malformed_source);
        CHECK(refused.error().message == nucleus::format("argv render: the flag of key 'cluster/mode' does not read back as that key with the delimiter '{}' and the space name '{}'", text, name));
        CHECK_FALSE(space.generate_completion(shell::bash, "myapp", delimiter, {}, name));
    }
    CHECK(argv::render_template(space, cli_delimiter::parse("_").value(), {}, "a-b"));
    CHECK_FALSE(argv::render_template(space, {}, path_of("cluster/node/way"), "a-b"));
}

TEST_CASE("a template leaves out a path that only register_schema declares, which completion offers", "[emit][argv][template]")
{
    config_space_builder builder;
    REQUIRE(builder.register_element(element("cluster", anchor::root())));
    REQUIRE(builder.register_element(element("mode", anchor::keyspace("cluster"))));
    REQUIRE(builder.register_schema("cluster/extra"));
    const config_space space = builder_result_test::built(builder);
    CHECK(listed(space, "cluster") == flags{"--mode"});
    CHECK(offered(space, "cluster") == flags{"--extra", "--mode"});
}
