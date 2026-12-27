#ifndef HPP_GUARD_NUCLEUS_TESTS_XML_KEYED_ROOT_SUPPORT_H
#define HPP_GUARD_NUCLEUS_TESTS_XML_KEYED_ROOT_SUPPORT_H

#include "xml/persist_artifact.h"
#include "xml/persist_test_support.h"

#include "known_failing/load_test_support.h"

#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>
#include <utility>

namespace nucleus::keyed_root_test {

using known_failing::outcome_with_reason;
using known_failing::sealed_space;
using xml_persist_test::temporary_artifact;

// The keyed container is the root of the document, or stands in the root `cluster`.
struct form
{
    config_space space;
    std::string  open;
    std::string  close;
};

inline config_space keyed_space(const anchor &above, const std::string &server, const std::string &key_field = "name")
{
    std::vector<schema_element> elements;
    if(!above.is_root())
        elements.push_back(element("cluster", anchor::root()));
    elements.push_back(element("server", above));
    elements.push_back(primary_key_element(key_field, anchor::keyspace(server)));
    for(const std::string field : {"host", "port", "extend", "inherit"})
        if(field != key_field)
            elements.push_back(element(field, anchor::keyspace(server)));
    return sealed_space(elements);
}

inline form as_root(const std::string &key_field = "name")
{
    return {keyed_space(anchor::root(), "server", key_field), "<server", ""};
}

inline form in_cluster()
{
    return {keyed_space(anchor::keyspace("cluster"), "cluster/server"), "<cluster", "</cluster>"};
}

// `rest` is the server without its start `<server`. An `inherit` stands on the root of either form.
inline std::string document_of(const form &shape, const std::string &rest, const std::string &inherit = "")
{
    const std::string attribute = inherit.empty() ? "" : " inherit=\"" + inherit + "\"";
    return shape.open + attribute + (shape.close.empty() ? "" : "><server") + rest + shape.close;
}

// Paths and messages of the second form, as they are in the first.
inline std::string without_cluster(std::string text)
{
    for(std::size_t at = text.find("cluster/"); at != std::string::npos; at = text.find("cluster/", at))
        text.erase(at, std::string("cluster/").size());
    return text;
}

inline temporary_artifact written(const std::string &text)
{
    expected<temporary_artifact, std::string> file = temporary_artifact::claim("server.xml");
    REQUIRE(file);
    xml_persist_test::write_text(*file, text);
    return std::move(file).value();
}

// The string and the file entry point.
inline std::vector<source_handle> sources_of(const temporary_artifact &file)
{
    std::vector<source_handle> sources;
    sources.push_back(source_handle(xml_source::from(xml_source_options::of_string(xml_persist_test::checked(file.read())))));
    sources.push_back(source_handle(xml_source::from(xml_source_options::of_file(file.file().string()))));
    return sources;
}

inline std::vector<std::string> stacked(const form &shape, const std::vector<std::string> &servers, const load_options &options)
{
    std::vector<source_stack>       stacks(2);
    std::vector<temporary_artifact> files;
    for(const std::string &server : servers)
    {
        files.push_back(written(document_of(shape, server)));
        std::vector<source_handle> sources = sources_of(files.back());
        for(std::size_t entry = 0; entry < stacks.size(); ++entry)
            stacks[entry].push_back(std::move(sources[entry]));
    }
    std::vector<std::string> outcomes;
    for(source_stack &stack : stacks)
        outcomes.push_back(without_cluster(outcome_with_reason(load_config(shape.space, stack, options))));
    return outcomes;
}

inline std::vector<std::string> chained(const form &shape, const std::string &derived, const std::string &base)
{
    const temporary_artifact child  = written(document_of(shape, derived, "base.xml"));
    const temporary_artifact parent = written(document_of(shape, base));
    std::vector<std::string> outcomes;
    for(const std::size_t entry : {std::size_t{0}, std::size_t{1}})
    {
        load_options options;
        options.document_paths = {"derived.xml"};
        options.make_document  = [&](const std::string &path)
        { return std::move(sources_of(path == "derived.xml" ? child : parent)[entry]); };
        outcomes.push_back(without_cluster(outcome_with_reason(load_config(shape.space, source_stack{}, options))));
    }
    return outcomes;
}

}

#endif
