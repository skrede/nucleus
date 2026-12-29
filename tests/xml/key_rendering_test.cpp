#include "xml/keyed_root_support.h"
#include "xml/document_rendering_test_support.h"

#include "nucleus/error.h"
#include "nucleus/format.h"
#include "nucleus/config_space.h"

#include "nucleus/xml/xml_emitter.h"

#include "nucleus/schema/anchor.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <utility>

using namespace nucleus;
using namespace nucleus::document_rendering_test;

namespace {

// `server` is the path of the keyed container. Its fields `extend` and `inherit` are the key or ordinary ones.
void check_key_reloads(const config_space &space, const std::string &server, const std::string &field, const std::string &key, const std::string &space_name)
{
    CAPTURE(server, field, key, space_name);
    const values    given{{server + "/" + field, key}, {server + "/host", "h"}, {server + "/port", "80"}};
    const rendering rendered = xml::render_document(checked_config(given), space, space_name);
    check_reloads(rendered, given, space_name, space);
    CHECK(outcome(loaded(*rendered, space_name, space, {.selection = key})) == outcome(load_result(checked_config(given))));
    CHECK(outcome(loaded(*rendered, space_name, space, {.selection = "other"})) == "invalid_selection");
}

config_space servers_keyed_by(const std::string &field)
{
    return keyed_root_test::keyed_space(anchor::keyspace("cluster"), "cluster/server", field);
}

}

TEST_CASE("a key named like a directive attribute is written as the key", "[xml][emit][key]")
{
    for(const std::string field : {"inherit", "extend", "name"})
        for(const std::string space_name : {"", "site"})
            for(const std::string key : {"a", "wide", " ", "a\rb", "<&>\"'"})
            {
                check_key_reloads(servers_keyed_by(field), "cluster/server", field, key, space_name);
                check_key_reloads(keyed_root_test::keyed_space(anchor::root(), "server", field), "server", field, key, space_name);
            }
}

TEST_CASE("a key is an attribute unless its name is a directive", "[xml][emit][key]")
{
    for(const auto &[field, attribute] : {std::pair<std::string, bool>{"name", true}, {"extended", true}, {"inherit", false}, {"extend", false}})
    {
        CAPTURE(field);
        const rendering rendered = xml::render_document(checked_config({{"cluster/server/" + field, "a"}}), servers_keyed_by(field));
        REQUIRE(rendered);
        CHECK((rendered->find("<server " + field + "=\"a\"") != std::string::npos) == attribute);
    }
}

TEST_CASE("a key named like a directive has one value per instance", "[xml][emit][key]")
{
    for(const std::string field : {"inherit", "extend", "name"})
    {
        const std::string path = "cluster/server/" + field;
        check_refused(xml::render_document(checked_config({{path + "[0]", "a"}, {path + "[1]", "b"}}), servers_keyed_by(field)), "key '" + path + "[0]': ordinal appears on non-repeated schema path");
    }
}

TEST_CASE("the text of a key named like a directive counts in every path of its instance", "[xml][emit][key][path_length]")
{
    const std::string fits(4096 - std::string("cluster/server//inherit").size(), 'k');
    for(const std::string field : {"extend", "inherit"})
    {
        CAPTURE(field);
        const std::string other    = field == "extend" ? "inherit" : "extend";
        const auto        rendered = [&field, &other](const std::string &key)
        { return xml::render_document(checked_config({{"cluster/server/" + field, key}, {"cluster/server/" + other, "1"}}), servers_keyed_by(field)); };
        check_reloads(rendered(fits), {{"cluster/server/" + field, fits}, {"cluster/server/" + other, "1"}}, "", servers_keyed_by(field));
        check_refused(rendered(fits + "kk"), "is longer than the 4096 characters that the reader takes");
    }
}

TEST_CASE("the text of a key that names no instance is refused with the reason of the reader", "[xml][emit][key]")
{
    const std::string subject = "in container 'cluster/server' ";
    for(const auto &[key, reason] : {std::pair<std::string, std::string>{"a/b", "holds the path separator '/'"},
                                     {"x[1]", "is shaped like a repeated-instance ordinal"},
                                     {"", "is empty: an empty value names no instance"},
                                     {"port", "collides with a declared element of the same name"}})
        for(const std::string field : {"name", "extend"})
        {
            CAPTURE(key, field);
            const config_space space = servers_keyed_by(field);
            check_refused(xml::render_document(checked_config({{"cluster/server/" + field, key}, {"cluster/server/host", "h"}}), space),
                          nucleus::format("xml emit: key 'cluster/server/{}': primary-key value '{}' {}{}", field, key, subject, reason));
            const load_result read = loaded(nucleus::format("<cluster><server><{0}>{1}</{0}><host>h</host></server></cluster>", field, key), "", space);
            REQUIRE_FALSE(read);
            CHECK(read.error().code == errc::schema_violation);
            CHECK(read.error().message.find(subject + reason) != std::string::npos);
        }
}
