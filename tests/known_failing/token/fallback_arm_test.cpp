#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/config_space.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

load_result load_arm(const std::string &arm)
{
    return load_values(builder_result_test::built(config_space_builder{}), {{"server/host", "${abs:server/missing ?? " + arm + "}"}, {"server/name", "a"}});
}

// What came through for every arm that loaded or was refused as a tree tokenizer nobody named.
std::vector<std::string> misjudged_among(const std::vector<std::string> &arms)
{
    std::vector<std::string> misjudged;
    for(const std::string &arm : arms)
    {
        const load_result result = load_arm(arm);
        if(result)
            misjudged.push_back(outcome(result));
        else if(result.error().message.find("unknown tree tokenizer category") != std::string::npos)
            misjudged.push_back(result.error().message);
    }
    return misjudged;
}

}

TEST_CASE("a nested token in an unquoted fallback arm is refused", "[known_failing][token][!shouldfail]")
{
    REQUIRE(misjudged_among({"${abs:server/name}", "${rel:./name}", "node-${abs:server/name}"}) == std::vector<std::string>{});
}

TEST_CASE("a nested token in a quoted fallback arm stays literal text", "[token]")
{
    for(const std::string token : {"${abs:server/name}", "${rel:./name}", "node-${abs:server/name}"})
        REQUIRE(outcome(load_arm("\"" + token + "\"")) == "loaded server/host=" + token + " server/name=a");
}
