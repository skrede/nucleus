#include "known_failing/keyed/keyed_test_support.h"

#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using flat_fields = std::vector<std::pair<std::string, std::string>>;

load_result load_flat(const std::vector<schema_element> &declared, flat_fields fields)
{
    for(auto &[path, value] : fields)
        path.insert(0, "endpoints/output/");
    return load_values(keyed_space(merge_mode::unite, declared), std::move(fields));
}

load_result load_tags(flat_fields fields)
{
    return load_flat({repeated_output_field("tag")}, std::move(fields));
}

load_result load_addresses(flat_fields fields)
{
    return load_flat({output_field("addr"), output_field("port")}, std::move(fields));
}

std::string instance_at(const config &loaded, std::size_t ordinal)
{
    std::string text;
    for(const std::string field : {"name", "addr", "port", "tag"})
        for(const std::string &value : loaded.get_all("endpoints/output[" + std::to_string(ordinal) + "]/" + field))
            text += (text.empty() ? "" : " ") + field + "=" + value;
    return text;
}

// The fields each instance holds, whatever shape they are stored in, or the reason for the refusal.
std::vector<std::string> instances_of(const load_result &result)
{
    if(!result)
        return {result.error().message};
    std::vector<std::string> instances;
    for(std::size_t left = result->get_all("endpoints/output/name").size(); left != 0; --left)
        instances.push_back(instance_at(*result, instances.size()));
    return instances;
}

std::string address_of(const std::string &name, const load_result &result)
{
    if(!result)
        return "refused";
    const std::vector<std::string> names = result->get_all("endpoints/output/name");
    for(std::size_t ordinal = 0; ordinal != names.size(); ++ordinal)
        if(names[ordinal] == name)
            return result->get("endpoints/output[" + std::to_string(ordinal) + "]/addr").value_or("none");
    return "no such instance";
}

}

TEST_CASE("flat repeated leaves join the instance their identifier opened", "[known_failing][keyed][!shouldfail]")
{
    const std::vector<std::vector<std::string>> instances{instances_of(load_tags({{"name", "a"}, {"tag", "x"}, {"tag", "y"}})),
                                                          instances_of(load_tags({{"name", "a"}, {"tag", "x"}, {"tag", "y"}, {"name", "b"}}))};
    REQUIRE(instances == std::vector<std::vector<std::string>>{{"name=a tag=x tag=y"}, {"name=a tag=x tag=y", "name=b"}});
}

TEST_CASE("a single flat leaf joins the instance its identifier opened", "[keyed]")
{
    REQUIRE(instances_of(load_tags({{"name", "a"}, {"tag", "x"}, {"name", "b"}, {"tag", "y"}})) == std::vector<std::string>{"name=a tag=x", "name=b tag=y"});
}

TEST_CASE("an identifier opens the next flat instance when a field was omitted", "[keyed]")
{
    REQUIRE(instances_of(load_addresses({{"name", "a"}, {"addr", "1"}, {"name", "b"}, {"addr", "2"}, {"port", "3"}})) ==
            std::vector<std::string>{"name=a addr=1", "name=b addr=2 port=3"});
}

TEST_CASE("an identifier opens the next flat instance when every field was given", "[keyed]")
{
    REQUIRE(instances_of(load_addresses({{"name", "a"}, {"addr", "1"}, {"port", "2"}, {"name", "b"}, {"addr", "3"}})) ==
            std::vector<std::string>{"name=a addr=1 port=2", "name=b addr=3"});
}

TEST_CASE("a flat field never joins an instance whose identifier follows it", "[keyed]")
{
    const load_result result = load_addresses({{"name", "a"}, {"addr", "1"}, {"port", "2"}, {"addr", "3"}, {"name", "b"}});
    REQUIRE_FALSE(result);
    REQUIRE(result.error().code == errc::layering_violation);
    REQUIRE(result.error().message.find("field 'addr' repeated") != std::string::npos);
    REQUIRE(result.error().message.find("endpoints/output") != std::string::npos);
}

TEST_CASE("a flat field joins the instance whose identifier precedes it", "[keyed]")
{
    const load_result result = load_addresses({{"name", "a"}, {"addr", "1"}, {"port", "2"}, {"name", "b"}, {"addr", "3"}});
    REQUIRE(address_of("a", result) == "1");
    REQUIRE(address_of("b", result) == "3");
}
