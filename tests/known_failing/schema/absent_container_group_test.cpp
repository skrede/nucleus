#include "known_failing/load_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/constraint_group.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

struct named_group
{
    std::string      form;
    constraint_group group;
};

std::vector<named_group> minimum_groups()
{
    const anchor at = anchor::keyspace("server/auth");
    return {{"choice exactly 1", choice("auth_mode", at).option(all_of({"token"})).option(all_of({"cert"})).exactly(1)},
            {"exclusion exactly 1", exclusion_group("auth_mode", at).members({"token", "cert"}).exactly(1)},
            {"exclusion at least 1", exclusion_group("auth_mode", at).members({"token", "cert"}).at_least(1)}};
}

config_space space_with(const constraint_group &group)
{
    config_space_builder builder;
    REQUIRE(builder.register_element(element("server", anchor::root())));
    for(const std::string name : {"host", "auth"})
        REQUIRE(builder.register_element(element(name, anchor::keyspace("server"))));
    for(const std::string name : {"token", "cert", "note"})
        REQUIRE(builder.register_element(element(name, anchor::keyspace("server/auth"))));
    REQUIRE(builder.register_constraint_group(group));
    return builder_result_test::built(builder);
}

std::vector<std::string> forms_that_load(const std::string &path)
{
    std::vector<std::string> loaded;
    for(const named_group &entry : minimum_groups())
        if(const load_result result = load_values(space_with(entry.group), {{path, "v"}}); result)
            loaded.push_back(entry.form + ": " + outcome(result));
    return loaded;
}

}

TEST_CASE("a minimum-cardinality group is enforced when its container is absent", "[known_failing][schema][!shouldfail]")
{
    REQUIRE(forms_that_load("server/host") == std::vector<std::string>{});
}

TEST_CASE("a minimum-cardinality group is enforced when its container is present", "[schema]")
{
    REQUIRE(forms_that_load("server/auth/note") == std::vector<std::string>{});
    REQUIRE(forms_that_load("server/auth/token").size() == minimum_groups().size());
}
