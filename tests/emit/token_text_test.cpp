#include "schema/artifact_replay_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/env/env_emitter.h"

#include "nucleus/xml/xml_emitter.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/argv_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/cli_flag.h"

#include "nucleus/keyspace/key_path.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::artifact_replay_test;

namespace {

// A load looks for "${" and for nothing else: docs/api-extending.md, "What happens to a resolver's output".
const std::vector<std::string> opening{"${abs:cluster/label}", "${", "a${b", "$${abs:cluster/label}", "x${}y", "\\${abs:cluster/label}", "a${abs:cluster/none ?? 'b'}"};
const std::vector<std::string> plain{"$", "$$", "a$", "$ {x}", "$$ {", "{x}", "$x", "}", "$}{"};

config_space cluster_space()
{
    const anchor cluster = anchor::keyspace("cluster");
    return sealed_space({element("cluster", anchor::root()), element("label", cluster), element("path", cluster), repeated_element("tag", cluster)});
}

content held_with(const std::string &name, const std::string &text)
{
    return {{"cluster/label", "L"}, {"cluster/tag[0]", "a"}, {"cluster/" + name, text}};
}

std::string by_hand(artifact form, const std::string &name, const std::string &text)
{
    const std::string tag(key_path::base_name(name));
    switch(form)
    {
        case artifact::argv:      return "--cluster-label=L\n--cluster-tag[0]=a\n--cluster-" + name + "=" + text + "\n";
        case artifact::env:       return "cluster/label=L\ncluster/tag[0]=a\ncluster/" + name + "=" + text + "\n";
        case artifact::xml:
        case artifact::blind_xml: return "<cluster><label>L</label><tag>a</tag><" + tag + ">" + text + "</" + tag + "></cluster>";
    }
    return {};
}

config held(const content &leaves)
{
    auto built = config::from_values(leaves);
    REQUIRE(built);
    return std::move(built).value();
}

void check_token_refused(const rendering &text, const std::string &key)
{
    CAPTURE(key);
    CHECK_FALSE(text);
    if(text)
        return;
    INFO(text.error().message);
    CHECK(text.error().code == errc::malformed_source);
    CHECK(text.error().message.find("key '" + key + "'") != std::string::npos);
    CHECK(text.error().message.find("holds '${', which a load reads as the opening of a token") != std::string::npos);
}

bool given_back(artifact form, const std::string &document, const content &wanted)
{
    const load_result loaded = replayed(form, document, values{}, cluster_space());
    return loaded && content_of(loaded) == wanted;
}

void check_refused_as_a_load_expands_it(artifact form, const std::string &name, const std::string &text)
{
    CAPTURE(form, name, text);
    const content wanted = held_with(name, text);
    CHECK_FALSE(given_back(form, by_hand(form, name, text), wanted));
    check_token_refused(rendered(form, held(wanted), cluster_space()), "cluster/" + name);
}

void check_rendered_as_a_load_keeps_it(artifact form, const std::string &name, const std::string &text)
{
    CAPTURE(form, name, text);
    const content wanted = held_with(name, text);
    CHECK(given_back(form, by_hand(form, name, text), wanted));
    const rendering written = rendered(form, held(wanted), cluster_space());
    REQUIRE(written);
    CHECK(given_back(form, *written, wanted));
}

}

TEST_CASE("a token text that a quoted arm loads is refused in every artifact", "[emit]")
{
    const config_space space  = cluster_space();
    const load_result  loaded = load_values(space, {{"cluster/label", "L"}, {"cluster/path", R"(${rel:none ?? "${abs:cluster/label}"})"}});
    REQUIRE(content_of(loaded) == content{{"cluster/label", "L"}, {"cluster/path", "${abs:cluster/label}"}});
    for(const artifact form : every_artifact)
    {
        CAPTURE(form);
        check_token_refused(rendered(form, *loaded, space), "cluster/path");
    }
}

TEST_CASE("an emitter writes exactly the texts that a load gives back", "[emit]")
{
    for(const artifact form : every_artifact)
        for(const std::string name : {"path", "tag[1]"})
        {
            for(const std::string &text : opening)
                check_refused_as_a_load_expands_it(form, name, text);
            for(const std::string &text : plain)
                check_rendered_as_a_load_keeps_it(form, name, text);
        }
}

TEST_CASE("the name of a selected instance that holds a token text is refused in every artifact", "[emit]")
{
    const std::string  quoted    = R"(${rel:none ?? "${rel:user}"})";
    const std::string  port      = "cluster/server/" + quoted + "/port";
    const config_space space     = server_space(key_of_server());
    const load_result  unwritten = load_values(space, {{port, "80"}});
    const load_result  written   = load_values(space, {{port, "80"}, {"cluster/server/name", quoted}});
    REQUIRE(content_of(unwritten) == content{{"cluster/server/port", "80"}});
    REQUIRE(content_of(written) == content{{"cluster/server/name", "${rel:user}"}, {"cluster/server/port", "80"}});
    for(const artifact form : every_artifact)
    {
        CAPTURE(form);
        check_token_refused(rendered(form, *unwritten, space), "cluster/server/name");
        check_token_refused(rendered(form, *written, space), "cluster/server/name");
    }
}

TEST_CASE("a token text in a configuration built by hand is refused with its key", "[emit]")
{
    const config_space space = cluster_space();
    for(const artifact form : every_artifact)
    {
        CAPTURE(form);
        check_token_refused(rendered(form, held({{"cluster/path", "${env.NQ_H}"}}), space), "cluster/path");
    }
}

TEST_CASE("a key that holds a token text is refused as by a load, and one with a dollar sign alone replays", "[emit]")
{
    const config_space open  = sealed_space({});
    const config       token = held({{"cluster/${rel:x}", "v"}});
    for(const artifact form : flat_artifacts)
        check_token_refused(rendered(form, token, open), "cluster/${rel:x}");
    check_refused(replayed(artifact::env, "cluster/${rel:x}=v\n", values{}, open), errc::unresolved_token, "reference in structural key position");
    const content dollar{{"cluster/$x", "v"}};
    REQUIRE(env::render_document(held(dollar)).value_or("refused") == "cluster/$x=v\n");
    CHECK(content_of(replayed(artifact::env, "cluster/$x=v\n", values{}, open)) == dollar);
    REQUIRE(argv::render_document(held(dollar)).value_or("refused") == "--cluster-$x=v\n");
    CHECK(content_of(load_config(open, source_stack{argv_source({"--cluster-$x=v"})})) == dollar);
    const rendering document = rendered(artifact::blind_xml, token, open);
    REQUIRE_FALSE(document);
    CHECK(document.error().code == errc::malformed_source);
    CHECK(document.error().message == "xml emit: key 'cluster/${rel:x}': segment '${rel:x}' is not a valid XML name");
}

TEST_CASE("an anchor beside the token text and a delimiter that holds one refuse nothing", "[emit]")
{
    const config loaded = held({{"cluster/a/path", "${env.NQ_H}"}, {"cluster/b/port", "80"}});
    CHECK(argv::render_document(loaded, {}, key_path({"cluster", "b"})).value_or("refused") == "--port=80\n");
    const auto delimiter = cli_delimiter::parse("${");
    REQUIRE(delimiter);
    CHECK(argv::render_document(held({{"cluster/port", "80"}}), *delimiter).value_or("refused") == "--cluster${port=80\n");
}

TEST_CASE("a template keeps an allowed value that holds a token text", "[emit]")
{
    schema_element path      = element("path", anchor::keyspace("cluster"));
    path.allowed_values      = {"${env.NQ_H}", "b"};
    const config_space space = sealed_space({element("cluster", anchor::root()), path});
    CHECK(argv::render_template(space).value_or("refused") == "--cluster-path= # allowed: ${env.NQ_H}|b\n");
    CHECK(env::render_template(space).value_or("refused") == "cluster/path= # allowed: ${env.NQ_H}|b\n");
    CHECK(xml::render_template(space).value_or("refused").find("${env.NQ_H}") != std::string::npos);
}
