#include "schema/artifact_replay_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"
#include "nucleus/config_node.h"
#include "nucleus/config_space.h"

#include "nucleus/env/env_emitter.h"

#include "nucleus/xml/xml_emitter.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/argv_emitter.h"
#include "nucleus/argv/multispace_argv_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/cli_flag.h"
#include "nucleus/schema/constraint_group.h"

#include "nucleus/keyspace/key_path.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <sstream>
#include <utility>

using namespace nucleus;
using namespace nucleus::artifact_replay_test;

namespace {

struct spelling
{
    std::string delimiter;
    std::string anchored_at;
    std::string space_name;

    cli_delimiter parsed_delimiter() const { return cli_delimiter::parse(delimiter).value(); }

    key_path anchor() const { return anchored_at.empty() ? key_path{} : key_path::parse(anchored_at).value(); }
};

const std::vector<values> with_ordinals{{{"a[0]/b", "1"}},
                                        {{"a[0]/b", "1"}, {"a[1]/b", "2"}},
                                        {{"a[0]/b[2]/c", "1"}, {"a[0]/d", "2"}},
                                        {{"a/n[0]/b", "1"}, {"a/t[0]", "x"}, {"a/t[1]", "y"}}};

config_space open_space() { return sealed_space({}); }

config loaded_by(const config_space &space, const values &given)
{
    load_result result = load_values(space, given);
    INFO(outcome_with_reason(result));
    REQUIRE(result);
    return std::move(result).value();
}

rendering flags_of(const config &from, const spelling &form)
{
    return argv::render_document(from, form.parsed_delimiter(), form.anchor(), form.space_name);
}

// A space without declarations recognizes no flag, so these are read without a recognizer.
source_handle read_back(const std::string &flags, const spelling &form)
{
    std::vector<std::string> args;
    std::istringstream       lines(flags);
    for(std::string line; std::getline(lines, line);)
        args.push_back(line);
    if(form.space_name.empty())
        return source_handle(argv_source(std::move(args)).delimit_with(form.parsed_delimiter()).anchor_at(form.anchor()));
    multispace_argv_source source(std::move(args));
    auto                   view = source.register_space(form.space_name).for_space(form.space_name);
    REQUIRE(view);
    return source_handle(view->delimit_with(form.parsed_delimiter()).anchor_at(form.anchor()));
}

// The base holds other values, so an artifact that is ignored does not pass for one that replays.
void check_replays(const config_space &space, const values &given, const spelling &form)
{
    CAPTURE(given, form.delimiter, form.anchored_at, form.space_name);
    const content   original = content_of(load_values(space, given));
    const rendering flags    = flags_of(loaded_by(space, given), form);
    REQUIRE(flags);
    CAPTURE(*flags);
    values base;
    for(const auto &[path, text] : given)
        base.emplace_back(path, "old");
    CHECK(content_of(load_config(space, source_stack{read_back(*flags, form)})) == original);
    CHECK(content_of(load_config(space, source_stack(source_handle(runtime_source(base)), read_back(*flags, form)))) == original);
}

void check_blind_refused(const values &given, const std::string &key, const std::string &element)
{
    const std::string reason = "xml emit: key '" + key + "': the space declares no repeated element, so no document gives '" + element + "' an ordinal";
    for(const std::string space_name : {"", "site"})
    {
        CAPTURE(key, element, space_name);
        const rendering document = xml::render_document_schema_blind(loaded_by(open_space(), given), space_name);
        REQUIRE_FALSE(document);
        CHECK(document.error().code == errc::malformed_source);
        CHECK(document.error().message == reason);
    }
}

config_space space_with_a_validator()
{
    config_space_builder builder;
    REQUIRE(builder.register_constraint_group(validate_group("any", anchor::root(), [](const config_node &) -> expected<void, std::string>
                                                             { return {}; })));
    return builder_result_test::built(builder);
}

}

TEST_CASE("the flag of an element with an ordinal that no schema declares holds the bracket", "[emit][argv]")
{
    for(const config_space &space : {open_space(), space_with_a_validator()})
    {
        CHECK(argv::render_document(loaded_by(space, {{"a[0]/b", "1"}})).value_or("refused") == "--a[0]-b=1\n");
        CHECK(argv::render_document(loaded_by(space, {{"a[0]/b[2]/c", "1"}})).value_or("refused") == "--a[0]-b[2]-c=1\n");
    }
}

TEST_CASE("flags with an ordinal that no schema declares load alone and over a base", "[emit][argv]")
{
    for(const config_space &space : {open_space(), space_with_a_validator()})
        for(const values &given : with_ordinals)
            for(const std::string delimiter : {"-", "__", "/"})
                for(const std::string space_name : {"", "site"})
                    check_replays(space, given, {delimiter, "", space_name});
    for(const std::string path : {"a/b", "a[0]/b"})
        CHECK_FALSE(recognizer_of(open_space())(key_path::parse(path).value()));
}

TEST_CASE("an anchor over an ordinal that no schema declares has flags only with that ordinal", "[emit][argv][anchor]")
{
    const values given{{"a[0]/b", "1"}};
    CHECK(flags_of(loaded_by(open_space(), given), {"-", "a[0]", ""}).value_or("refused") == "--b=1\n");
    for(const std::string space_name : {"", "site"})
        check_replays(open_space(), given, {"-", "a[0]", space_name});
    const rendering refused = flags_of(loaded_by(open_space(), given), {"-", "a", ""});
    REQUIRE_FALSE(refused);
    CHECK(refused.error().code == errc::malformed_source);
    CHECK(refused.error().message == "argv render: beneath the anchor 'a' no flag can name 'a[0]' of key 'a[0]/b'; give the anchor that ordinal or place it further up");
}

TEST_CASE("a document without a schema refuses an ordinal that no schema declares", "[emit][xml]")
{
    check_blind_refused({{"a[0]/b", "1"}}, "a[0]/b", "a");
    check_blind_refused({{"a[0]/b", "1"}, {"a[1]/b", "2"}}, "a[0]/b", "a");
    check_blind_refused({{"a/t[0]", "1"}, {"a/t[1]", "2"}}, "a/t[0]", "a/t");
    check_blind_refused({{"a/n[3]/b", "1"}}, "a/n[3]/b", "a/n");
}

TEST_CASE("a configuration without an ordinal keeps its artifacts in a space without a schema", "[emit][argv][xml]")
{
    const values       given{{"a/b", "1"}, {"a/c/d", "2"}};
    const config_space space = open_space();
    CHECK(flags_of(loaded_by(space, given), {"-", "", ""}).value_or("refused") == "--a-b=1\n--a-c-d=2\n");
    check_replays(space, given, {"-", "", ""});
    const std::string document = xml::render_document_schema_blind(loaded_by(space, given)).value_or("refused");
    CHECK(content_of(replayed(artifact::blind_xml, document, values{}, space)) == content(given.begin(), given.end()));
}

TEST_CASE("the environment keeps an ordinal that no schema declares", "[emit][env]")
{
    const config_space space = open_space();
    for(const values &given : with_ordinals)
    {
        const std::string lines = env::render_document(loaded_by(space, given)).value_or("refused");
        CHECK(content_of(replayed(artifact::env, lines, values{}, space)) == content(given.begin(), given.end()));
    }
}

TEST_CASE("a space that declares a path and a configuration built by hand keep the plain ordinal", "[emit][argv][xml]")
{
    const std::vector<schema_element> containers{element("cluster", anchor::root()), repeated_element("node", anchor::keyspace("cluster"))};
    config_space_builder              by_path;
    for(const schema_element &each : containers)
        REQUIRE(by_path.register_element(each));
    REQUIRE(by_path.register_schema("cluster/node/port"));
    const config_space by_element = sealed_space({containers[0], containers[1], element("port", anchor::keyspace("cluster/node"))});
    for(const config_space &space : {by_element, builder_result_test::built(by_path)})
        CHECK(argv::render_document(loaded_by(space, {{"cluster/node[0]/port", "80"}})).value_or("refused") == "--cluster-node-0-port=80\n");
    const auto by_hand = config::from_values({{"a[0]/b", "1"}});
    REQUIRE(by_hand);
    CHECK(argv::render_document(*by_hand).value_or("refused") == "--a-0-b=1\n");
    const std::string document = xml::render_document_schema_blind(*by_hand).value_or("refused");
    CHECK(content_of(replayed(artifact::blind_xml, document, values{}, open_space())) == content{{"a/b", "1"}});
}
