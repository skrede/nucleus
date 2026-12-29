#include "known_failing/load_test_support.h"

#include "support/builder_result_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/argv/argv_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/tokenizer/tokenizer.h"
#include "nucleus/tokenizer/resolve_error.h"
#include "nucleus/tokenizer/tree_tokenizer.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using values = std::vector<std::pair<std::string, std::string>>;

struct refused_segment
{
    std::string text;
    std::string reason;
};

// `loop` gives itself, `broken` and `absent` fail, and every other field gives a longer one, so its expansion never ends.
token_result emitted(const tree_access &access)
{
    const std::string field(access.field_name);
    if(field == "loop")
        return std::string("${emit.loop}");
    if(field == "broken")
        return nucleus::unexpected(resolve_error(resolve_errc::type_mismatch, "the host holds no text"));
    if(field == "absent")
        return nucleus::unexpected(resolve_error(resolve_errc::missing_field, "the host holds no such field"));
    return "${emit." + field + "x}";
}

// cluster / server / {name, port, user}, keyed by `name`, with the tree tokenizer `emit`
config_space server_space()
{
    const anchor         server = anchor::keyspace("cluster/server");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", server),
                                      element("port", server), element("user", server)})
        REQUIRE(builder.register_element(each));
    REQUIRE(builder.install_tree_tokenizer(tree_tokenizer("emit", emitted)));
    return builder_result_test::built(builder);
}

// The flags of a load in which only `segment` names the server, or the error code and message.
std::string flags_of(const std::string &segment, const load_options &options = {})
{
    const std::string server = "cluster/server/" + segment;
    const load_result loaded = load_values(server_space(), {{server + "/port", "1"}, {server + "/user", "port"}}, options);
    if(!loaded)
        return outcome_with_reason(loaded);
    const auto rendered = argv::render_document(*loaded);
    REQUIRE(rendered);
    return *rendered;
}

void check_refused(const std::vector<refused_segment> &segments)
{
    for(const refused_segment &each : segments)
    {
        INFO("segment: " << each.text);
        CHECK(flags_of(each.text) == "unresolved_token: reference resolution failed for 'cluster/server/name', given as '" + each.text + "': " + each.reason);
    }
}

}

TEST_CASE("a nested token in a fallback arm of an instance name is refused", "[reference][identity]")
{
    const std::string reason = "nested token '${rel:user}' in a fallback arm is not resolved; quote the whole arm to use it as text";
    check_refused({{"${rel:port ?? ${rel:user}}", reason}, {"${rel:none ?? ${rel:user}}", reason}, {R"(${rel:port ?? pre"${rel:user}"})", reason}});
}

TEST_CASE("a nested token in a reference path of an instance name is refused", "[reference][identity]")
{
    check_refused({{"${rel:${rel:user}}", "nested token '${rel:user}' in an abs: or rel: path is not resolved; a path is read as written"}});
}

TEST_CASE("an instance name whose token does not parse is refused", "[reference][identity]")
{
    check_refused({{"${abs:}", "invalid abs: path '': key path is empty"},
                   {"${rel:port", "unterminated ${ in value"},
                   {"${emit.f(x=1)}", "tree tokenizer token '${emit.f(x=1)}' takes no argument list"}});
}

TEST_CASE("an instance name of a category that no tree tokenizer has is refused", "[reference][identity]")
{
    check_refused({{"${env.FOO}", "unknown tree tokenizer category 'env'"}, {"${FOO}", "unrecognized token body 'FOO'"}});
}

TEST_CASE("an instance name whose expansion does not end is refused", "[reference][identity]")
{
    check_refused({{"${emit.loop}", "cyclic reference: emit.loop -> emit.loop"}, {"${emit.deeper}", "token expansion depth 16 exceeded"}});
}

TEST_CASE("an instance name for which a tree tokenizer of the host fails is refused", "[reference][identity]")
{
    check_refused({{"${emit.broken}", "the host holds no text"}});
}

TEST_CASE("an absent target in an instance name does not hide the failure of a later token", "[reference][identity]")
{
    const std::string unknown = "unknown tree tokenizer category 'env'";
    check_refused({{"${rel:none}${rel:port ?? ${rel:user}}", "nested token '${rel:user}' in a fallback arm is not resolved; quote the whole arm to use it as text"},
                   {"${rel:none}-${rel:${rel:user}}", "nested token '${rel:user}' in an abs: or rel: path is not resolved; a path is read as written"},
                   {"${rel:none}${abs:}", "invalid abs: path '': key path is empty"},
                   {"${rel:none}${rel:port", "unterminated ${ in value"},
                   {"${rel:none}${rel:it's}", "unterminated ${ in value: ' at offset 19 is never closed"},
                   {"${rel:none}${emit.loop}", "cyclic reference: emit.loop -> emit.loop"},
                   {"${rel:none}${emit.broken}", "the host holds no text"},
                   {"${rel:none}${env.FOO}", unknown},
                   {"${emit.absent}${env.FOO}", unknown},
                   {"${server.port}-${env.FOO}", unknown},
                   {"${rel:none}${rel:port}${env.FOO}", unknown}});
}

TEST_CASE("an instance name whose target is absent loads and gives no key flag", "[reference][identity]")
{
    for(const std::string segment : {"${rel:none}", "${rel:none ?? rel:other}", "${rel:none ?? }", "${rel:..}", "${server.port}", "${emit.absent}",
                                     "${rel:none}${rel:none}", "${rel:none}-${rel:port}", "${rel:port}${rel:none}"})
    {
        INFO("segment: " << segment);
        CHECK(flags_of(segment) == "--cluster-server-port=1\n--cluster-server-user=port\n");
    }
}

TEST_CASE("an instance name that resolves gives the key flag", "[reference][identity]")
{
    CHECK(flags_of(R"(${rel:port ?? "${rel:user}"})") == "--cluster-server-name=1\n--cluster-server-port=1\n--cluster-server-user=port\n");
}

TEST_CASE("an instance name with an absent target charges each of its tokens once", "[reference][identity]")
{
    const std::string segment = "${rel:port}${rel:none}";
    load_options      options;
    options.expansion_budget = 2;
    CHECK(flags_of(segment, options) == "--cluster-server-port=1\n--cluster-server-user=port\n");
    options.expansion_budget = 1;
    CHECK(flags_of(segment, options) == "unresolved_token: reference resolution failed for 'cluster/server/name', given as '" + segment + "': substitution budget (1) exceeded");
}

TEST_CASE("the name of an instance that is not selected cannot fail the load", "[reference][identity]")
{
    load_options options;
    options.selection = "a";
    for(const std::string segment : {"${rel:${rel:user}}", "${rel:port ?? ${rel:user}}", "${env.FOO}", "${emit.loop}", "${emit.broken}"})
    {
        INFO("segment: " << segment);
        const values content{{"cluster/server/a/port", "1"}, {"cluster/server/" + segment + "/port", "2"}};
        CHECK(outcome_with_reason(load_values(server_space(), content, options)) == "loaded cluster/server/port=1");
    }
}
