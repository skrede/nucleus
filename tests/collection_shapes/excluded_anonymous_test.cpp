#include "collection_shapes.h"

#include "nucleus/config_space.h"
#include "nucleus/strain_scope.h"

#include "support/builder_result_test_support.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/xml/xml_source.h"

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <string>
#include <vector>
#include <utility>

namespace {

using policy = nucleus::strain_scope_policy;
using chain  = std::map<std::string, std::string>;

const std::string base_origin    = " [0|path:base.xml|anonymous|0]";
const std::string derived_origin = " [1|path:derived.xml|anonymous|1]";

struct supplied
{
    std::string content;
    std::string key;
    std::string text;
};

nucleus::config_space anonymous_space()
{
    using nucleus::anchor;
    nucleus::config_space_builder builder;
    REQUIRE(builder.register_element(nucleus::element("cluster", anchor::root())));
    REQUIRE(builder.register_element(nucleus::element("mode", anchor::keyspace("cluster"))));
    REQUIRE(builder.register_element(nucleus::element("server", anchor::keyspace("cluster"))));
    REQUIRE(builder.register_element(nucleus::primary_key_element("name", anchor::keyspace("cluster/server"))));
    REQUIRE(builder.register_element(nucleus::element("host", anchor::keyspace("cluster/server"))));
    REQUIRE(builder.register_element(nucleus::element("port", anchor::keyspace("cluster/server"))));
    REQUIRE(builder.register_element(nucleus::repeated_element("tag", anchor::keyspace("cluster/server"))));
    REQUIRE(builder.register_element(nucleus::repeated_element("node", anchor::keyspace("cluster/server"))));
    REQUIRE(builder.register_element(nucleus::element("host", anchor::keyspace("cluster/server/node"))));
    REQUIRE(builder.register_element(nucleus::element("port", anchor::keyspace("cluster/server/node"))));
    return nucleus::builder_result_test::built(builder);
}

nucleus::config_space root_keyed_space()
{
    using nucleus::anchor;
    nucleus::config_space_builder builder;
    REQUIRE(builder.register_element(nucleus::primary_key_element("name", anchor::root())));
    REQUIRE(builder.register_element(nucleus::element("host", anchor::root())));
    REQUIRE(builder.register_element(nucleus::element("port", anchor::root())));
    return nucleus::builder_result_test::built(builder);
}

nucleus::load_result load_named_chain(const nucleus::config_space &space, const chain &documents, policy scope)
{
    nucleus::load_options opts;
    opts.document_paths = {"derived.xml"};
    opts.make_document  = [documents](const std::string &path)
    {
        auto document = nucleus::xml_source::from(nucleus::xml_source_options::of_string(documents.at(nucleus::shapes::filename_of(path))));
        document.with_space_name("engine");
        return nucleus::source_handle(std::move(document));
    };
    opts.selection = "primary";
    opts.scope     = scope;
    return nucleus::load_config(space, nucleus::source_stack{}, opts);
}

// file_level excludes the derived document, so the base's content stays. The other policies let the derived one win.
void check_kept(const supplied &base, const supplied &derived)
{
    const chain documents = {{"base.xml", "<cluster><server>" + base.content + "</server><server name='primary'><port>1</port></server></cluster>"},
                             {"derived.xml", "<cluster inherit='base.xml'><server>" + derived.content + "</server></cluster>"}};
    for(const policy scope : {policy::file_level, policy::space_open_container_closed, policy::container_open_until_next_strain})
    {
        CAPTURE(scope);
        const bool               frozen = scope == policy::file_level;
        const std::string        line   = frozen ? base.key + " = " + base.text + base_origin : derived.key + " = " + derived.text + derived_origin;
        std::vector<std::string> absent;
        if(base.key != derived.key)
            absent.push_back(frozen ? derived.key : base.key);
        nucleus::shapes::require_lines(nucleus::shapes::load_chain(anonymous_space(), documents, "derived.xml", scope),
                                       {line, "cluster/server/port = 1" + base_origin}, absent);
    }
}

}

TEST_CASE("an excluded document leaves the field an anonymous instance supplied", "[collection_shapes][restoration][anonymous]")
{
    check_kept({"<host>h1</host>", "cluster/server/host", "h1"}, {"<host>h2</host>", "cluster/server/host", "h2"});
}

TEST_CASE("an excluded document leaves the repeated leaf an anonymous instance supplied", "[collection_shapes][restoration][anonymous]")
{
    check_kept({"<tag>t1</tag>", "cluster/server/tag[0]", "t1"}, {"<tag>t2</tag>", "cluster/server/tag[0]", "t2"});
}

TEST_CASE("an excluded document leaves the nested instance an anonymous instance supplied", "[collection_shapes][restoration][anonymous]")
{
    check_kept({"<node><host>h1</host></node>", "cluster/server/node[0]/host", "h1"},
               {"<node><port>2</port></node>", "cluster/server/node[0]/port", "2"});
}

TEST_CASE("an excluded document leaves a general field beside a key at the root", "[collection_shapes][restoration][anonymous]")
{
    const chain documents = {{"base.xml", "<engine><host>h1</host><primary><port>1</port></primary></engine>"},
                             {"derived.xml", "<engine inherit='base.xml'><host>h2</host></engine>"}};
    for(const policy scope : {policy::file_level, policy::space_open_container_closed, policy::container_open_until_next_strain})
    {
        CAPTURE(scope);
        const std::string host = scope == policy::file_level ? "host = h1" + base_origin : "host = h2" + derived_origin;
        nucleus::shapes::require_lines(load_named_chain(root_keyed_space(), documents, scope), {host, "port = 1" + base_origin}, {});
    }
}

TEST_CASE("an excluded document brings back nothing of an instance that is not selected", "[collection_shapes][restoration]")
{
    const chain                documents = {{"base.xml", "<cluster><server name='primary'><port>1</port></server><server name='other'><host>h1</host><tag>t1</tag></server></cluster>"},
                                            {"derived.xml", "<cluster inherit='base.xml'><server name='other' extend='narrow'><host>h2</host><tag>t2</tag></server></cluster>"}};
    const nucleus::load_result loaded    = nucleus::shapes::load_chain(anonymous_space(), documents, "derived.xml", policy::file_level);
    REQUIRE(loaded);
    CHECK(loaded->keys() == std::vector<std::string>{"cluster/server/name", "cluster/server/port"});
}

TEST_CASE("a document that widens the selected instance leaves the content around it frozen", "[collection_shapes][restoration]")
{
    const chain documents = {{"base.xml", "<cluster><mode>1</mode><server><host>h1</host></server><server name='primary'><port>1</port></server></cluster>"},
                             {"derived.xml", "<cluster inherit='base.xml'><mode>2</mode><server><host>h2</host></server><server name='primary' extend='wide'><port>2</port></server></cluster>"}};
    nucleus::shapes::require_lines(nucleus::shapes::load_chain(anonymous_space(), documents, "derived.xml", policy::file_level),
                                   {"cluster/mode = 1" + base_origin, "cluster/server/host = h1" + base_origin, "cluster/server/port = 2" + derived_origin}, {});
}
