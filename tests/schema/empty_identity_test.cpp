#include "known_failing/keyed/keyed_test_support.h"

#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/env/env_source.h"

#include "nucleus/argv/argv_source.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

const std::string empty_key        = "primary-key value '' in container 'cluster/server' is empty: an empty value names no instance";
const std::string empty_identifier = "identifier 'name' of keyed collection 'endpoints/output' is empty: an empty value names no instance";

config_space servers()
{
    return sealed_space({element("cluster", anchor::root()),
                         element("server", anchor::keyspace("cluster")),
                         primary_key_element("name", anchor::keyspace("cluster/server")),
                         element("port", anchor::keyspace("cluster/server"))});
}

xml_source document(const std::string &text)
{
    return xml_source::from(xml_source_options::of_string(text));
}

void check_refused(const load_result &result, errc code, const std::string &fault)
{
    INFO(outcome_with_reason(result));
    CHECK_FALSE(result);
    if(result)
        return;
    CHECK(result.error().code == code);
    CHECK(result.error().message.find(fault) != std::string::npos);
}

}

TEST_CASE("an empty primary-key value from a flat source is refused", "[schema][key]")
{
    const config_space space = servers();
    const auto         named = [&](const std::string &name)
    { return load_values(space, {{"cluster/server/name", name}}); };
    const auto beside_an_instance = [&](const std::string &name)
    { return load_config(space, source_stack{runtime_source({{"cluster/server/port", "1"}}), env_source({{"cluster/server/name", name}})}); };
    const auto flagged = [&](const std::string &name)
    { return load_config(space, source_stack{argv_source({"--cluster-server-name=" + name})}); };
    check_refused(named(""), errc::schema_violation, empty_key);
    check_refused(beside_an_instance(""), errc::schema_violation, empty_key);
    check_refused(flagged(""), errc::schema_violation, empty_key);
    CHECK(outcome(named("a")) == "loaded cluster/server/name=a");
    CHECK(outcome(beside_an_instance("a")) == "loaded cluster/server/name=a cluster/server/port=1");
    CHECK(outcome(flagged("a")) == "loaded cluster/server/name=a");
}

TEST_CASE("an empty identifier of a keyed collection is refused from any source", "[schema][keyed]")
{
    const config_space space = keyed_space(merge_mode::unite, {});
    for(const std::string path : {"endpoints/output/name", "endpoints/output[0]/name"})
    {
        CAPTURE(path);
        check_refused(load_values(space, {{path, ""}}), errc::schema_violation, empty_identifier);
        CHECK(outcome(load_values(space, {{path, "a"}})) == "loaded endpoints/output[0]/name=a");
    }
    const std::pair<std::string, std::string> documents[]{
            {"<endpoints><output><name/></output></endpoints>", "<endpoints><output><name>a</name></output></endpoints>"},
            {"<endpoints><output name=\"\"/></endpoints>", "<endpoints><output name=\"a\"/></endpoints>"}};
    for(const auto &[empty, named] : documents)
    {
        CAPTURE(empty);
        check_refused(load_config(space, source_stack{document(empty)}), errc::schema_violation, empty_identifier);
        CHECK(outcome(load_config(space, source_stack{document(named)})) == "loaded endpoints/output[0]/name=a");
    }
}

TEST_CASE("a keyed identifier is not judged as a path segment", "[schema][keyed]")
{
    const config_space space = keyed_space(merge_mode::unite, {});
    CHECK(outcome(load_values(space, {{"endpoints/output[0]/name", "a/b"}})) == "loaded endpoints/output[0]/name=a/b");
}

TEST_CASE("an empty primary key in a document is refused by the reader", "[schema][key]")
{
    const load_result result = load_config(servers(), source_stack{document("<cluster><server name=\"\"/></cluster>")});
    check_refused(result, errc::malformed_source, "explicit empty primary-key value in container 'cluster/server'");
}
