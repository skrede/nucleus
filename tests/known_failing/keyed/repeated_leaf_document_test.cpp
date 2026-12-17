#include "known_failing/keyed/keyed_test_support.h"

#include "known_failing/load_test_support.h"

#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/schema.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

xml_source output_document(const std::string &name, const std::vector<std::string> &tags)
{
    std::string text = "<endpoints><output><name>" + name + "</name>";
    for(const std::string &tag : tags)
        text += "<tag>" + tag + "</tag>";
    return xml_source::from(xml_source_options::of_string(text + "</output></endpoints>"));
}

std::vector<std::string> keys_of_one_layer(merge_mode mode, const std::vector<std::string> &tags)
{
    const load_result result = load_config(keyed_space(mode, {repeated_output_field("tag")}), source_stack{output_document("a", tags)}, {});
    return result ? result->keys() : std::vector<std::string>{result.error().message};
}

// The tags of every output after two layers were merged, joined by blanks.
std::string tags_of_two_layers(merge_mode mode, const std::vector<std::string> &lower, const std::vector<std::string> &upper)
{
    const load_result result = load_config(keyed_space(mode, {repeated_output_field("tag")}),
                                           source_stack{output_document("a", lower), output_document("b", upper)}, {});
    if(!result)
        return result.error().message;
    std::string text;
    for(const std::string &tag : result->get_all("endpoints/output/tag"))
        text += (text.empty() ? "" : " ") + tag;
    return text;
}

}

TEST_CASE("a keyed merge keeps every value of a repeated leaf", "[known_failing][keyed][!shouldfail]")
{
    const std::vector<std::string> kept{tags_of_two_layers(merge_mode::unite, {"1", "2", "3"}, {"4", "5", "6"}),
                                        tags_of_two_layers(merge_mode::replace_by_key, {"1", "2", "3"}, {"4", "5", "6"})};
    REQUIRE(kept == std::vector<std::string>{"1 2 3 4 5 6", "1 2 3 4 5 6"});
}

TEST_CASE("a keyed merge keeps the value of a leaf given once and an ordinal merge keeps every value", "[keyed]")
{
    REQUIRE(tags_of_two_layers(merge_mode::unite, {"1"}, {"4"}) == "1 4");
    REQUIRE(tags_of_two_layers(merge_mode::replace_by_key, {"1"}, {"4"}) == "1 4");
    REQUIRE(tags_of_two_layers(merge_mode::replace_by_ordinal, {"1", "2", "3"}, {"4", "5", "6"}) == "4 5 6");
}

TEST_CASE("a keyed merge stores a repeated leaf in its indexed shape", "[known_failing][keyed][!shouldfail]")
{
    const std::vector<std::string>              unmerged = keys_of_one_layer(merge_mode::replace_by_ordinal, {"x"});
    const std::vector<std::vector<std::string>> merged{keys_of_one_layer(merge_mode::unite, {"x"}), keys_of_one_layer(merge_mode::replace_by_key, {"x"})};
    REQUIRE(merged == std::vector<std::vector<std::string>>{unmerged, unmerged});
}

TEST_CASE("an ordinal merge stores a repeated leaf in its indexed shape", "[keyed]")
{
    REQUIRE(keys_of_one_layer(merge_mode::replace_by_ordinal, {"x"}) == std::vector<std::string>{"endpoints/output[0]/name", "endpoints/output[0]/tag[0]"});
    REQUIRE(keys_of_one_layer(merge_mode::replace_by_ordinal, {"x", "y"}) ==
            std::vector<std::string>{"endpoints/output[0]/name", "endpoints/output[0]/tag[0]", "endpoints/output[0]/tag[1]"});
}
