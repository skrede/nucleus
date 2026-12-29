#include "schema/artifact_replay_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/argv/argv_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/converters.h"

#include "nucleus/keyspace/key_path.h"

#include <catch2/catch_test_macros.hpp>

#include <any>
#include <string>
#include <vector>
#include <cstdint>
#include <utility>
#include <optional>
#include <typeindex>
#include <functional>
#include <string_view>

using namespace nucleus;
using namespace nucleus::artifact_replay_test;

namespace {

const values two_servers{{"cluster/server/a/user", "ua"}, {"cluster/server/a/node[0]/at", "1"}, {"cluster/server/b/user", "ub"}};

// Every artifact holds the loaded values and the name in the key field, and gives exactly that when it is loaded.
void check_replays_with_key(const schema_element &key, const values &base, const std::optional<std::string> &selection, const std::string &name)
{
    const config_space space  = server_space(key);
    const load_result  loaded = load_values(space, base, {.selection = selection});
    content            wanted = content_of(loaded);
    REQUIRE(wanted.emplace(key.declared_path().str(), name).second);
    for(const artifact form : every_artifact)
    {
        CAPTURE(form, key.declared_path().str(), name);
        const rendering text = rendered(form, *loaded, space);
        REQUIRE(text);
        const bool flat = form == artifact::argv || form == artifact::env;
        CHECK(content_of(replayed(form, *text, base, space, {.selection = flat ? selection : name})) == wanted);
    }
}

schema_element allowing(std::vector<std::string> allowed)
{
    schema_element key = key_of_server();
    key.allowed_values = std::move(allowed);
    return key;
}

schema_element converted_by(std::function<expected<std::any, std::string>(std::string_view)> converter)
{
    schema_element key = key_of_server();
    key.type_identity  = std::type_index(typeid(std::int32_t));
    key.converter      = std::move(converter);
    return key;
}

config_space space_with_registered_converter()
{
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), converted_by({}), element("user", key_of_server().at)})
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.register_converter<std::int32_t>(make_scalar_converter<std::int32_t>()));
    return builder_result_test::built(builder);
}

void check_name_refused(const config_space &space, const values &base, const std::string &name, errc code, const std::string &reason)
{
    CAPTURE(name, reason);
    const load_result loaded = load_values(space, base);
    REQUIRE(loaded);
    for(const artifact form : every_artifact)
    {
        CAPTURE(form);
        const rendering text = rendered(form, *loaded, space);
        REQUIRE_FALSE(text);
        CHECK(text.error().code == errc::malformed_source);
        CHECK(text.error().message.find("key 'cluster/server/name'") != std::string::npos);
        CHECK(text.error().message.find("the name '" + name + "' of the selected instance") != std::string::npos);
        CHECK(text.error().message.find(reason) != std::string::npos);
    }
    check_refused(replayed(artifact::argv, "--cluster-server-name=" + name, base, space), code, reason);
    check_refused(replayed(artifact::env, "cluster/server/name=" + name, base, space), code, reason);
    check_refused(replayed(artifact::xml, "<cluster><server name=\"" + name + "\"><user>u</user></server></cluster>", base, space), code, reason);
}

}

TEST_CASE("every artifact of a selected server holds the key that no layer wrote and replays under its selection", "[schema][strain][replay][xml]")
{
    schema_element required = key_of_server();
    required.required       = true;
    for(const schema_element &key : {key_of_server(), key_of_server("extend"), key_of_server("inherit"), required})
    {
        check_replays_with_key(key, two_servers, "a", "a");
        check_replays_with_key(key, {{"cluster/server/a/user", "ua"}}, std::nullopt, "a");
        check_replays_with_key(key, {{"cluster/server/${rel:port}/port", "web"}, {"cluster/server/b/port", "9"}}, "${rel:port}", "web");
    }
    for(const std::string field : {"name", "extend"})
        check_replays_with_key(primary_key_element(field, anchor::keyspace("server")), {{"server/a/user", "ua"}, {"server/b/user", "ub"}}, "a", "a");
}

TEST_CASE("the key stands in the artifact and not in the configuration", "[schema][strain][replay][xml]")
{
    const config_space space  = server_space(key_of_server());
    const load_result  loaded = load_values(space, two_servers, {.selection = "a"});
    REQUIRE(loaded);
    CHECK(rendered(artifact::env, *loaded, space).value() == "cluster/server/name=a\ncluster/server/node[0]/at=1\ncluster/server/user=ua\n");
    CHECK(rendered(artifact::xml, *loaded, space).value().find("<server name=\"a\">") != std::string::npos);
    CHECK(rendered(artifact::blind_xml, *loaded, space).value().find("<name>a</name>") != std::string::npos);
    CHECK(loaded->keys() == std::vector<std::string>{"cluster/server/node[0]/at", "cluster/server/user"});
    CHECK(loaded->size() == 2);
    CHECK_FALSE(loaded->contains("cluster/server/name"));
}

TEST_CASE("an artifact gets no key where nothing is selected or a layer wrote it", "[schema][strain][replay][xml]")
{
    const config_space space = server_space(key_of_server());
    for(const values &base : {values{{"cluster/server/user", "u"}}, values{{"cluster/server/a/name", "a"}, {"cluster/server/a/user", "u"}}})
        for(const artifact form : every_artifact)
        {
            CAPTURE(form);
            const load_result loaded = load_values(space, base);
            CHECK(content_of(replayed(form, rendered(form, *loaded, space).value(), base, space)) == content_of(loaded));
        }
    const config built = config::from_values({{"cluster/server/user", "u"}}).value();
    for(const artifact form : every_artifact)
        CHECK(rendered(form, built, space).value().find("name") == std::string::npos);
}

TEST_CASE("the key at the root of the keyspace is held by the flat artifacts, and XML has no container for it", "[schema][strain][replay][xml]")
{
    const config_space space = sealed_space({primary_key_element("name", anchor::root()), element("port", anchor::root())});
    const values       base{{"a/port", "1"}, {"b/port", "2"}};
    const load_result  loaded = load_values(space, base, {.selection = "a"});
    REQUIRE(loaded);
    for(const artifact form : flat_artifacts)
        CHECK(content_of(replayed(form, rendered(form, *loaded, space).value(), base, space, {.selection = "a"})) == content{{"name", "a"}, {"port", "1"}});
    const rendering document = rendered(artifact::xml, *loaded, space, "site");
    REQUIRE_FALSE(document);
    CHECK(document.error().code == errc::malformed_source);
    CHECK(document.error().message == "xml emit: key 'name': a primary key has no XML container");
}

TEST_CASE("a name that its key field does not take is refused in every artifact as it is in a load", "[schema][strain][replay][xml]")
{
    const values server{{"cluster/server/a/user", "u"}};
    check_name_refused(server_space(allowing({"b", "c"})), server, "a", errc::schema_violation, "field 'cluster/server/name' value 'a' is not one of the allowed values");
    const auto refusing = [](std::string_view) -> expected<std::any, std::string>
    { return unexpected(std::string("no port of a server")); };
    check_name_refused(server_space(converted_by(refusing)), server, "a", errc::failed_conversion, "no port of a server");
    check_name_refused(space_with_registered_converter(), server, "a", errc::failed_conversion, make_scalar_converter<std::int32_t>()("a").error());
    for(const auto &[name, reason] : values{{"x/y", "holds the path separator '/'"}, {"", "is empty: an empty value names no instance"}, {"x[1]", "is shaped like a repeated-instance ordinal"}, {"user", "collides with a declared element of the same name"}})
        check_name_refused(server_space(key_of_server()), {{"cluster/server/${rel:port}/port", name}}, name, errc::schema_violation, reason);
}

TEST_CASE("a name that its key field takes is rendered", "[schema][strain][replay][xml]")
{
    check_replays_with_key(allowing({"a", "c"}), two_servers, "a", "a");
    check_replays_with_key(converted_by(make_scalar_converter<std::int32_t>()), {{"cluster/server/7/user", "u"}}, "7", "7");
    check_replays_with_key(converted_by({}), two_servers, "a", "a");
}

TEST_CASE("flags whose anchor leaves the key field out are rendered whatever the name", "[schema][strain][replay]")
{
    const load_result loaded = load_values(server_space(allowing({"b"})), {{"cluster/server/a/node[0]/at", "1"}});
    REQUIRE(loaded);
    CHECK(argv::render_document(*loaded, {}, key_path::parse("cluster/server/node").value()).value() == "--0-at=1\n");
    CHECK_FALSE(argv::render_document(*loaded, {}, key_path::parse("cluster/server").value()));
}
