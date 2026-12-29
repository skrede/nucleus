#include "known_failing/keyed/keyed_test_support.h"

#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/argv_emitter.h"

#include "nucleus/env/env_source.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using flat_fields = std::vector<std::pair<std::string, std::string>>;

const std::vector<schema_element> tag_fields{repeated_output_field("tag"), output_field("addr")};
const std::vector<schema_element> hop_fields{repeated_output_field("hop"), element("host", anchor::keyspace("endpoints/output/hop")),
                                             repeated_element("tag", anchor::keyspace("endpoints/output/hop"))};

config_space control_space(const std::vector<schema_element> &fields)
{
    return builder_result_test::built(output_builder(merge_mode::replace_by_ordinal, fields));
}

xml_source output_document(const std::string &name, const std::vector<std::string> &tags)
{
    std::string text = "<endpoints><output><name>" + name + "</name>";
    for(const std::string &tag : tags)
        text += "<tag>" + tag + "</tag>";
    return xml_source::from(xml_source_options::of_string(text + "</output></endpoints>"));
}

void check_refused(const load_result &result, errc code, const std::vector<std::string> &fragments)
{
    CHECK_FALSE(result);
    if(result)
        return;
    CHECK(result.error().code == code);
    for(const std::string &fragment : fragments)
    {
        CAPTURE(result.error().message, fragment);
        CHECK(result.error().message.find(fragment) != std::string::npos);
    }
}

config_space node_outputs(merge_mode mode)
{
    config_space_builder builder;
    REQUIRE(builder.register_element(element("cluster", anchor::root())));
    REQUIRE(builder.register_element(repeated_element("node", anchor::keyspace("cluster"))));
    REQUIRE(builder.register_element(merging(repeated_element("output", anchor::keyspace("cluster/node")), mode)));
    REQUIRE(builder.register_element(element("name", anchor::keyspace("cluster/node/output"))));
    if(mode != merge_mode::replace_by_ordinal)
        REQUIRE(builder.register_identity_group(identity_group("outputs", anchor::keyspace("cluster/node")).members({"output"}).field("name")));
    return builder_result_test::built(builder);
}

config_space nested_identified(merge_mode mode)
{
    config_space_builder builder = output_builder(mode, {repeated_output_field("s"), element("k", anchor::keyspace("endpoints/output/s"))});
    if(mode != merge_mode::replace_by_ordinal)
    {
        key_by_name(builder);
        REQUIRE(builder.register_identity_group(identity_group("keys", anchor::keyspace("endpoints/output")).members({"s"}).field("k")));
    }
    return builder_result_test::built(builder);
}

}

TEST_CASE("a repeated leaf in a keyed instance is stored at the paths the ordinal control stores", "[keyed][repeated_leaf]")
{
    const std::string expected = "loaded endpoints/output[0]/name=a endpoints/output[0]/tag[0]=x endpoints/output[0]/tag[1]=y";
    CHECK(outcome(load_config(control_space(tag_fields), source_stack{output_document("a", {"x", "y"})})) == expected);
    for(const merge_mode mode : {merge_mode::unite, merge_mode::replace_by_key})
        CHECK(outcome(load_config(keyed_space(mode, tag_fields), source_stack{output_document("a", {"x", "y"})})) == expected);
}

TEST_CASE("a keyed merge of two documents keeps every value of a repeated leaf", "[keyed][repeated_leaf]")
{
    const std::string expected = "loaded endpoints/output[0]/name=a endpoints/output[0]/tag[0]=1 endpoints/output[0]/tag[1]=2 endpoints/output[0]/tag[2]=3 "
                                 "endpoints/output[1]/name=b endpoints/output[1]/tag[0]=4 endpoints/output[1]/tag[1]=5 endpoints/output[1]/tag[2]=6";
    for(const merge_mode mode : {merge_mode::unite, merge_mode::replace_by_key})
        CHECK(outcome(load_config(keyed_space(mode, tag_fields), source_stack{output_document("a", {"1", "2", "3"}), output_document("b", {"4", "5", "6"})})) ==
              expected);
}

TEST_CASE("flat repeated leaves load as the explicit form loads without a merge mode", "[keyed][repeated_leaf][flat]")
{
    flat_fields plain{{"endpoints/output/name", "a"}, {"endpoints/output/tag", "x"}, {"endpoints/output/tag", "y"}};
    flat_fields control{{"endpoints/output[0]/name", "a"}, {"endpoints/output[0]/tag", "x"}, {"endpoints/output[0]/tag", "y"}};
    CHECK(outcome(load_values(keyed_space(merge_mode::unite, tag_fields), plain)) == outcome(load_values(control_space(tag_fields), control)));
    plain.emplace_back("endpoints/output/name", "b");
    control.emplace_back("endpoints/output[1]/name", "b");
    CHECK(outcome(load_values(keyed_space(merge_mode::unite, tag_fields), plain)) == outcome(load_values(control_space(tag_fields), control)));
    CHECK(outcome(load_values(control_space(tag_fields), control)) ==
          "loaded endpoints/output[0]/name=a endpoints/output[0]/tag[0]=x endpoints/output[0]/tag[1]=y endpoints/output[1]/name=b");
}

TEST_CASE("argv flags repeating a leaf of a keyed instance load with its ordinals", "[keyed][repeated_leaf][argv]")
{
    const config_space space = keyed_space(merge_mode::unite, tag_fields);
    argv_source        argv(std::vector<std::string>{"--endpoints-output-name=a", "--endpoints-output-tag=x", "--endpoints-output-tag=y"});
    argv.recognize_with(recognizer_of(space));
    CHECK(outcome(load_config(space, source_stack{runtime_source(flat_fields{}), std::move(argv)})) ==
          "loaded endpoints/output[0]/name=a endpoints/output[0]/tag[0]=x endpoints/output[0]/tag[1]=y");
}

TEST_CASE("the argv artifact of a keyed collection with a repeated leaf replays over its base", "[keyed][repeated_leaf][argv]")
{
    const std::vector<std::string> flags{"--endpoints-output-0-name=a", "--endpoints-output-0-tag[0]=x", "--endpoints-output-0-tag[1]=y"};
    for(const merge_mode mode : {merge_mode::unite, merge_mode::replace_by_key})
    {
        const config_space space  = keyed_space(mode, tag_fields);
        const load_result  loaded = load_config(space, source_stack{output_document("a", {"x", "y"})});
        CHECK(argv::render_document(*loaded).value() == flags[0] + "\n" + flags[1] + "\n" + flags[2] + "\n");
        CHECK(outcome(load_config(space, source_stack{output_document("a", {"v", "w", "u"}), argv_source(flags).recognize_with(recognizer_of(space))})) == outcome(loaded));
    }
}

TEST_CASE("a repeated leaf inside a nested ordinal container of a keyed instance keeps every value", "[keyed][repeated_leaf]")
{
    const flat_fields fields{{"endpoints/output[0]/name", "a"}, {"endpoints/output[0]/hop[1]/tag", "x"}, {"endpoints/output[0]/hop[1]/tag", "y"}};
    const std::string control = outcome(load_values(control_space(hop_fields), fields));
    CHECK(control == "loaded endpoints/output[0]/hop[1]/tag[0]=x endpoints/output[0]/hop[1]/tag[1]=y endpoints/output[0]/name=a");
    CHECK(outcome(load_values(keyed_space(merge_mode::unite, hop_fields), fields)) == control);
}

TEST_CASE("a source without duplicate_keys gives a repeated leaf of a keyed instance one value", "[keyed][repeated_leaf][env]")
{
    const std::vector<std::string> fragments{"does not support duplicate_keys", "endpoints/output"};
    const flat_fields              keyed{{"endpoints/output/name", "a"}, {"endpoints/output/tag", "x"}, {"endpoints/output/tag", "y"}};
    const flat_fields              control{{"endpoints/output[0]/name", "a"}, {"endpoints/output[0]/tag", "x"}, {"endpoints/output[0]/tag", "y"}};
    check_refused(load_config(keyed_space(merge_mode::unite, tag_fields), source_stack{runtime_source(flat_fields{}), env_source(keyed)}),
                  errc::layering_violation, fragments);
    check_refused(load_config(control_space(tag_fields), source_stack{runtime_source(flat_fields{}), env_source(control)}), errc::layering_violation,
                  fragments);
}

TEST_CASE("a nested repeated container of a keyed instance must be addressed", "[keyed][addressing]")
{
    const flat_fields              unaddressed{{"endpoints/output[0]/name", "a"}, {"endpoints/output[0]/hop/host", "h"}};
    const std::vector<std::string> fragments{"addresses repeated container 'endpoints/output/hop'"};
    check_refused(load_values(control_space(hop_fields), unaddressed), errc::malformed_source, fragments);
    check_refused(load_values(keyed_space(merge_mode::unite, hop_fields), unaddressed), errc::malformed_source, fragments);
    const flat_fields addressed{{"endpoints/output[0]/name", "a"}, {"endpoints/output[0]/hop[0]/host", "h"}};
    CHECK(outcome(load_values(control_space(hop_fields), addressed)) == "loaded endpoints/output[0]/hop[0]/host=h endpoints/output[0]/name=a");
    CHECK(outcome(load_values(keyed_space(merge_mode::unite, hop_fields), addressed)) == outcome(load_values(control_space(hop_fields), addressed)));
}

TEST_CASE("the repeated element enclosing a keyed collection must be addressed", "[keyed][addressing]")
{
    const std::vector<std::string> fragments{"addresses repeated container 'cluster/node'"};
    check_refused(load_values(node_outputs(merge_mode::replace_by_ordinal), {{"cluster/node/output[0]/name", "a"}}), errc::malformed_source, fragments);
    check_refused(load_values(node_outputs(merge_mode::unite), {{"cluster/node/output[0]/name", "a"}}), errc::malformed_source, fragments);
    const std::string control = outcome(load_values(node_outputs(merge_mode::replace_by_ordinal), {{"cluster/node[0]/output[0]/name", "a"}}));
    CHECK(control == "loaded cluster/node[0]/output[0]/name=a");
    CHECK(outcome(load_values(node_outputs(merge_mode::unite), {{"cluster/node[0]/output/name", "a"}})) == control);
}

TEST_CASE("an identified collection inside a keyed instance must be addressed", "[keyed][addressing]")
{
    const flat_fields              unaddressed{{"endpoints/output[0]/name", "a"}, {"endpoints/output[0]/s/k", "1"}};
    const std::vector<std::string> fragments{"addresses repeated container 'endpoints/output/s'"};
    check_refused(load_values(nested_identified(merge_mode::replace_by_ordinal), unaddressed), errc::malformed_source, fragments);
    check_refused(load_values(nested_identified(merge_mode::unite), unaddressed), errc::malformed_source, fragments);
    const flat_fields addressed{{"endpoints/output[0]/name", "a"}, {"endpoints/output[0]/s[0]/k", "1"}};
    const std::string control = outcome(load_values(nested_identified(merge_mode::replace_by_ordinal), addressed));
    CHECK(control == "loaded endpoints/output[0]/name=a endpoints/output[0]/s[0]/k=1");
    CHECK(outcome(load_values(nested_identified(merge_mode::unite), addressed)) == control);
}

TEST_CASE("a flat field that does not repeat, given twice in one instance, is still refused", "[keyed][repeated_leaf][flat]")
{
    check_refused(load_values(keyed_space(merge_mode::unite, tag_fields), {{"endpoints/output/name", "a"}, {"endpoints/output/addr", "1"}, {"endpoints/output/addr", "2"}}),
                  errc::layering_violation, {"field 'addr' repeated"});
}
