#include "completion/anchored_flag_test_support.h"

#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/config_space.h"

#include "nucleus/argv/argv_source.h"

#include "nucleus/completion/completion.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::anchored_flags;

namespace {

using entries = std::vector<std::pair<std::string, std::string>>;

// cluster / {node[], server (keyed by name)}, each of the three with route[] / {id, hop, box / {id, v, in / id}} merged by `identifier`
config_space merged_space(merge_mode mode, const std::string &identifier)
{
    const anchor         cluster = anchor::keyspace("cluster");
    config_space_builder builder;
    REQUIRE(builder.register_element(element("cluster", anchor::root())));
    REQUIRE(builder.register_element(repeated_element("node", cluster)));
    REQUIRE(builder.register_element(element("server", cluster)));
    REQUIRE(builder.register_element(primary_key_element("name", anchor::keyspace("cluster/server"))));
    for(const std::string home : {"cluster", "cluster/node", "cluster/server"})
    {
        const anchor route = anchor::keyspace(home + "/route");
        const anchor box   = anchor::keyspace(home + "/route/box");
        for(const schema_element &each : {merging(repeated_element("route", anchor::keyspace(home)), mode), element("id", route), element("hop", route), element("box", route), element("id", box), element("v", box), element("in", box), element("id", anchor::keyspace(home + "/route/box/in"))})
            REQUIRE(builder.register_element(each));
        REQUIRE(builder.register_identity_group(identity_group(home + " routes", anchor::keyspace(home)).members({"route"}).field(identifier)));
    }
    return builder_result_test::built(builder);
}

load_result with_flags(const config_space &space, const std::string &anchored_at, const std::vector<std::string> &typed, const entries &base, bool recognized)
{
    argv_source source(typed);
    source.anchor_at(path_of(anchored_at));
    if(recognized)
        source.recognize_with(recognizer_of(space));
    return load_config(space, source_stack{runtime_source(base), std::move(source)}, {});
}

void check_offers(const config_space &space, const std::string &anchored_at, const flags &fields, const flags &containers)
{
    flags words = fields;
    words.insert(containers.begin(), containers.end());
    CHECK(offered(space, anchored_at) == words);
    CHECK(helped(space, anchored_at) == words);
    CHECK(listed(space, anchored_at) == fields);
    const auto zsh = space.generate_completion(shell::zsh, "myapp", {}, path_of(anchored_at));
    REQUIRE(zsh);
    CHECK(((zsh->find("--id") != std::string::npos) || (zsh->find("--in-id") != std::string::npos)) == !fields.empty());
    CHECK((zsh->find("--v") != std::string::npos) == fields.contains("--v"));
}

struct refusal
{
    errc        code;
    std::string reason;
};

void check_refused(const config_space &space, const std::string &anchored_at, const std::vector<std::string> &typed, const entries &base, const refusal &why)
{
    for(const bool recognized : {true, false})
    {
        CAPTURE(anchored_at, typed, recognized);
        const load_result refused = with_flags(space, anchored_at, typed, base, recognized);
        REQUIRE_FALSE(refused);
        CHECK(refused.error().code == why.code);
        CHECK_THAT(refused.error().message, Catch::Matchers::ContainsSubstring(why.reason));
    }
}

// An anchor on `box`, where its server stands in the base, and where it loads.
struct placed_anchor
{
    std::string anchored_at;
    std::string written;
    std::string loaded;
};

const std::vector<placed_anchor> outside_other_collections{{"cluster/route/box", "cluster", "cluster"},
                                                           {"cluster/server/route/box", "cluster/server/a", "cluster/server"},
                                                           {"cluster/server[0]/route/box", "cluster/server[0]", "cluster/server[0]"}};

}

TEST_CASE("flags that state the identifier of a merged entry are offered and add that entry", "[completion][anchor]")
{
    const merge_mode   mode       = GENERATE(merge_mode::replace_by_key, merge_mode::unite);
    const std::string  identifier = GENERATE("box/id", "box/in/id");
    const std::string  named      = identifier == "box/id" ? "--id" : "--in-id";
    const config_space space      = merged_space(mode, identifier);
    for(const placed_anchor &each : outside_other_collections)
        for(const bool recognized : {true, false})
        {
            CAPTURE(each.anchored_at, identifier, recognized);
            check_offers(space, each.anchored_at, {"--id", "--v", "--in-id"}, {"--in"});
            const entries     base{{nucleus::format("{}/route[0]/{}", each.written, identifier), "r0"}, {each.written + "/route[0]/hop", "h"}};
            const load_result added = with_flags(space, each.anchored_at, {named + "=r1", "--v=9"}, base, recognized);
            CHECK(known_failing::outcome_with_reason(added) == nucleus::format("loaded {0}/route[0]/{1}=r0 {0}/route[0]/hop=h {0}/route[1]/{1}=r1 {0}/route[1]/box/v=9", each.loaded, identifier));
            check_refused(space, each.anchored_at, {"--v=9"}, base, {errc::schema_violation, nucleus::format("has an instance with no '{}' identifier", identifier)});
        }
}

TEST_CASE("no flag is offered where an ordinal around the merged collection is missing or in the anchor", "[completion][anchor]")
{
    const config_space space = merged_space(GENERATE(merge_mode::replace_by_key, merge_mode::unite), "box/id");
    const entries      base{{"cluster/node[0]/route[0]/box/id", "r0"}, {"cluster/node[0]/route[0]/hop", "h"}};
    for(const std::string anchored_at : {"cluster/node/route/box", "cluster/node[0]/route/box"})
        check_offers(space, anchored_at, {}, {});
    const refusal unnamed{errc::malformed_source, "without naming an instance"};
    const refusal conflicting{errc::schema_violation, "conflicting concrete paths"};
    for(const std::vector<std::string> &typed : {std::vector<std::string>{"--id=r1", "--v=9"}, {"--id=r1"}, {"--v=9"}})
        check_refused(space, "cluster/node/route/box", typed, base, unnamed);
    check_refused(space, "cluster/node[0]/route/box", {"--id=r1", "--v=9"}, base, conflicting);
    check_refused(space, "cluster/node[0]/route/box", {"--id=r1"}, base, conflicting);
    check_refused(space, "cluster/node[0]/route/box", {"--v=9"}, base, {errc::schema_violation, "missing its identifier field 'box/id'"});
}

TEST_CASE("no flag is offered where the identifier of the merged entry stands outside the anchor", "[completion][anchor]")
{
    const config_space space = merged_space(GENERATE(merge_mode::replace_by_key, merge_mode::unite), "id");
    const entries      base{{"cluster/route[0]/id", "r0"}, {"cluster/route[0]/hop", "h"}};
    check_offers(space, "cluster/route/box", {}, {});
    for(const std::vector<std::string> &typed : {std::vector<std::string>{"--id=r1", "--v=9"}, {"--id=r1"}, {"--v=9"}})
        check_refused(space, "cluster/route/box", typed, base, {errc::schema_violation, "has an instance with no 'id' identifier"});
}

TEST_CASE("an ordinal in the anchor selects an entry of a merged collection to change", "[completion][anchor]")
{
    const config_space space = merged_space(GENERATE(merge_mode::replace_by_key, merge_mode::unite), GENERATE("box/id", "id"));
    const entries      base{{"cluster/route[0]/box/id", "r0"}, {"cluster/route[0]/box/v", "1"}, {"cluster/route[0]/id", "r0"}};
    check_offers(space, "cluster/route[0]/box", {"--id", "--v", "--in-id"}, {"--in"});
    for(const bool recognized : {true, false})
        CHECK(known_failing::outcome_with_reason(with_flags(space, "cluster/route[0]/box", {"--v=9"}, base, recognized)) == "loaded cluster/route[0]/box/id=r0 cluster/route[0]/box/v=9 cluster/route[0]/id=r0");
}
