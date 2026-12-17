#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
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

// Every form that is not refused as a schema violation naming the group and its container.
std::vector<std::string> forms_not_refused(const std::string &path)
{
    std::vector<std::string> admitted;
    for(const named_group &entry : minimum_groups())
    {
        const load_result result = load_values(space_with(entry.group), {{path, "v"}});
        if(result)
            admitted.push_back(entry.form + ": " + outcome(result));
        else if(result.error().code != errc::schema_violation || result.error().message.find("'auth_mode' on 'server/auth'") == std::string::npos)
            admitted.push_back(entry.form + ": " + result.error().message);
    }
    return admitted;
}

}

TEST_CASE("a minimum-cardinality group is enforced when its container is absent", "[schema]")
{
    REQUIRE(forms_not_refused("server/host") == std::vector<std::string>{});
}

TEST_CASE("a minimum-cardinality group is enforced when its container is present", "[schema]")
{
    REQUIRE(forms_not_refused("server/auth/note") == std::vector<std::string>{});
    REQUIRE(forms_not_refused("server/auth/token") == std::vector<std::string>{"choice exactly 1: loaded server/auth/token=v", "exclusion exactly 1: loaded server/auth/token=v", "exclusion at least 1: loaded server/auth/token=v"});
}
