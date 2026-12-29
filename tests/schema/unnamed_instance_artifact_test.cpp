#include "schema/artifact_replay_support.h"

#include "nucleus/error.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/schema.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <string>

using namespace nucleus;
using namespace nucleus::artifact_replay_test;

namespace {

// An absent target and an empty last arm.
const std::array<std::string, 2> names_without_value{"${rel:port}", "${rel:port ?? }"};

schema_element required_key()
{
    schema_element key = key_of_server();
    key.required       = true;
    return key;
}

values with_second_server(values base, const std::string &field, const std::string &text)
{
    base.emplace_back("cluster/server/b/" + field, text);
    return base;
}

void check_replays_equal(artifact form, const config_space &space, const values &base, const load_options &selected, const load_options &replay)
{
    CAPTURE(form, base.size());
    const load_result loaded = load_values(space, base, selected);
    const content     wanted = content_of(loaded);
    CHECK(wanted == content{{"cluster/server/user", "u"}});
    const rendering text = rendered(form, *loaded, space);
    REQUIRE(text);
    CHECK(content_of(replayed(form, *text, base, space, replay)) == wanted);
}

}

// docs/cli-grammar.md, "Flat replay and repeated anchors".
TEST_CASE("the document of a server whose name finds no value reloads equal without a selection and refuses one", "[schema][strain][replay][xml]")
{
    const config_space space = server_space(key_of_server());
    for(const std::string &name : names_without_value)
        for(const artifact form : xml_artifacts)
        {
            CAPTURE(name, form);
            const values       base{{"cluster/server/" + name + "/user", "u"}};
            const load_options selected{.selection = name};
            check_replays_equal(form, space, base, selected, {});
            check_replays_equal(form, space, with_second_server(base, "user", "u2"), selected, {});
            const std::string text = rendered(form, *load_values(space, base, selected), space).value();
            check_refused(replayed(form, text, base, space, selected), errc::invalid_selection, "the container holds no primary-keyed instances");
        }
}

TEST_CASE("the flat artifacts of a server whose name finds no value replay equal over the base", "[schema][strain][replay]")
{
    for(const schema_element &key : {key_of_server(), required_key()})
        for(const std::string &name : names_without_value)
            for(const artifact form : flat_artifacts)
            {
                CAPTURE(name, key.required);
                const config_space space = server_space(key);
                const values       base{{"cluster/server/" + name + "/user", "u"}};
                check_replays_equal(form, space, base, {.selection = name}, {.selection = name});
                check_replays_equal(form, space, with_second_server(base, "port", "9"), {.selection = name}, {.selection = name});
            }
}

// docs/cli-grammar.md, "Flat replay and repeated anchors".
TEST_CASE("the flat artifacts of a server whose name finds no value are refused where another server states the same unique field", "[schema][strain][replay]")
{
    const config_space space = server_space(key_of_server());
    for(const std::string &name : names_without_value)
        for(const artifact form : flat_artifacts)
        {
            CAPTURE(name, form);
            const values       base = with_second_server({{"cluster/server/" + name + "/user", "u"}}, "user", "u2");
            const load_options selected{.selection = name};
            const std::string  text = rendered(form, *load_values(space, base, selected), space).value();
            check_refused(replayed(form, text, base, space, selected), errc::layering_violation, "unique field 'user' in container 'cluster/server' has duplicate value 'u' across instances");
        }
}

TEST_CASE("a document without the key that its schema requires is not written", "[schema][strain][replay][xml]")
{
    const config_space space = server_space(required_key());
    for(const std::string &name : names_without_value)
        for(const artifact form : xml_artifacts)
        {
            CAPTURE(name, form);
            const load_result loaded = load_values(space, {{"cluster/server/" + name + "/user", "u"}});
            REQUIRE(loaded);
            const rendering text = rendered(form, *loaded, space);
            REQUIRE_FALSE(text);
            CHECK(text.error().code == errc::malformed_source);
            CHECK(text.error().message == "xml emit: key 'cluster/server/name': required primary key is absent");
        }
}

TEST_CASE("a hand-written document without a required key is refused by a load", "[schema][strain][replay][xml]")
{
    check_refused(replayed(artifact::xml, "<cluster><server><user>u</user></server></cluster>", {}, server_space(required_key())), errc::schema_violation, "required field 'cluster/server/name' is missing");
}
