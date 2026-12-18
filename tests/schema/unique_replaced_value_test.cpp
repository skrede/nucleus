#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/strain_scope.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using values = std::vector<std::pair<std::string, std::string>>;
using layers = std::vector<values>;

const anchor              below_server = anchor::keyspace("cluster/server");
const strain_scope_policy policies[]   = {strain_scope_policy::file_level, strain_scope_policy::space_open_container_closed,
                                          strain_scope_policy::container_open_until_next_strain};

std::vector<schema_element> server_elements(bool keyed)
{
    std::vector<schema_element> elements{element("cluster", anchor::root()),
                                         keyed ? element("server", anchor::keyspace("cluster")) : repeated_element("server", anchor::keyspace("cluster"))};
    if(keyed)
        elements.push_back(primary_key_element("name", below_server));
    elements.push_back(element("host", below_server));
    elements.push_back(unique_element("user", below_server));
    return elements;
}

values at(const std::string &instance, const values &content)
{
    values entries;
    for(const auto &[path, text] : content)
        entries.emplace_back("cluster/server" + instance + "/" + path, text);
    return entries;
}

values both(values first, const values &second)
{
    first.insert(first.end(), second.begin(), second.end());
    return first;
}

load_options selecting(const std::string &selected, strain_scope_policy scope)
{
    load_options options;
    options.selection = selected;
    options.scope     = scope;
    return options;
}

load_result stacked(const layers &stack, const load_options &options)
{
    source_stack sources;
    for(const values &layer : stack)
        sources.push_back(source_handle(runtime_source(layer)));
    return load_config(sealed_space(server_elements(true)), sources, options);
}

load_result chained(const std::string &base, const std::string &derived, const load_options &options)
{
    const std::map<std::string, std::string> documents{{"base.xml", "<cluster>" + base + "</cluster>"},
                                                       {"derived.xml", "<cluster inherit='base.xml'>" + derived + "</cluster>"}};

    load_options chain   = options;
    chain.document_paths = {"derived.xml"};
    chain.make_document  = [documents](const std::string &path)
    { return source_handle(xml_source::from(xml_source_options::of_string(documents.at(path.substr(path.find_last_of("/\\") + 1))))); };
    return load_config(sealed_space(server_elements(true)), source_stack{}, chain);
}

// Content that names no instance cannot stand beside ordinals, so the ordinal forms hold what each instance loads by key.
bool loads_by_ordinal(const std::string &first, const std::string &second)
{
    const values indexed = both(at("[0]", {{"user", first}}), at("[1]", {{"user", second}}));
    const bool   keyed   = load_values(sealed_space(server_elements(true)), indexed).has_value();
    CHECK(load_values(sealed_space(server_elements(false)), indexed).has_value() == keyed);
    return keyed;
}

void check_verdict(const load_result &result, const std::string &shared)
{
    INFO(outcome(result));
    if(shared.empty())
    {
        CHECK(result.has_value());
        return;
    }
    CHECK_FALSE(result);
    CHECK((!result && result.error().code == errc::layering_violation));
    CHECK((!result && result.error().message == "unique field 'user' in container 'cluster/server' has duplicate value '" + shared + "' across instances: 'a', 'b'"));
}

std::string shown(const layers &stack)
{
    std::string text;
    for(const values &layer : stack)
    {
        text += "|";
        for(const auto &[path, written] : layer)
            text += " " + path + "=" + written;
    }
    return text;
}

// Flat layers carry no inheritance layer, so under every policy content above an instance's own value replaces it.
void check_stacked(const layers &stack, const std::string &first, const std::string &second, const std::string &shared)
{
    INFO(shown(stack));
    CHECK(loads_by_ordinal(first, second) == shared.empty());
    for(const strain_scope_policy scope : policies)
    {
        CAPTURE(scope);
        for(const std::string selected : {"a", "b"})
            check_verdict(stacked(stack, selecting(selected, scope)), shared);
        if(!shared.empty())
            continue;
        CHECK(outcome(stacked(stack, selecting("a", scope))).ends_with("cluster/server/user=" + first));
        CHECK(outcome(stacked(stack, selecting("b", scope))).ends_with("cluster/server/user=" + second));
    }
}

}

TEST_CASE("a unique value is compared as content that names no instance replaces it", "[schema][unique]")
{
    const values above = at("", {{"user", "2"}});
    check_stacked({both(at("/a", {{"user", "1"}}), at("/b", {{"user", "2"}})), above}, "2", "2", "2");
    check_stacked({at("/a", {{"user", "1"}}), above, at("/b", {{"user", "2"}})}, "2", "2", "2");
    check_stacked({at("/a", {{"user", "1"}}), at("", {{"user", "3"}}), at("/b", {{"user", "1"}})}, "3", "1", "");
}

TEST_CASE("a unique reference is compared as content that names no instance replaces it", "[schema][unique]")
{
    const values first = at("/a", {{"host", "1"}, {"user", "${rel:host}"}});
    check_stacked({both(first, at("/b", {{"host", "2"}, {"user", "${rel:host}"}})), at("", {{"user", "2"}})}, "2", "2", "2");
    check_stacked({first, at("", {{"user", "2"}}), at("/b", {{"host", "2"}, {"user", "${rel:host}"}})}, "2", "2", "2");
    check_stacked({first, at("", {{"user", "3"}}), at("/b", {{"host", "1"}, {"user", "${rel:host}"}})}, "3", "1", "");
}

TEST_CASE("a replacing value that holds a reference resolves in each instance", "[schema][unique]")
{
    const values above = at("", {{"user", "${rel:host}"}});
    check_stacked({both(at("/a", {{"host", "1"}, {"user", "1"}}), at("/b", {{"host", "1"}, {"user", "2"}})), above}, "1", "1", "1");
    check_stacked({both(at("/a", {{"host", "1"}, {"user", "1"}}), at("/b", {{"host", "2"}, {"user", "1"}})), above}, "1", "2", "");
}

TEST_CASE("content that names no instance and replaces no own value is not compared", "[schema][unique]")
{
    check_stacked({at("", {{"user", "2"}}), both(at("/a", {{"user", "1"}}), at("/b", {{"user", "2"}}))}, "1", "2", "");
    const layers inherited{at("", {{"user", "1"}}), both(at("/a", {{"user", "1"}}), at("/b", {{"host", "2"}}))};
    for(const strain_scope_policy scope : policies)
        CHECK(outcome(stacked(inherited, selecting("b", scope))) == "loaded cluster/server/host=2 cluster/server/user=1");
    const std::string literals   = "<server name='a'><user>1</user></server><server name='b'><user>2</user></server>";
    const std::string references = "<server name='a'><host>1</host><user>${rel:host}</user></server><server name='b'><host>2</host><user>${rel:host}</user></server>";
    for(const std::string &base : {literals, references})
        for(const strain_scope_policy scope : policies)
            for(const std::string selected : {"a", "b"})
            {
                CAPTURE(base, scope, selected);
                check_verdict(chained(base, "<server><user>2</user></server>", selecting(selected, scope)), scope == strain_scope_policy::file_level ? "" : "2");
            }
}
