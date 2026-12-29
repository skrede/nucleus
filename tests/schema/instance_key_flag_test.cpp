#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/env/env_emitter.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/argv_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/keyspace/key_path.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

using values = std::vector<std::pair<std::string, std::string>>;

const values server_a{{"cluster/server/a/user", "ua"}, {"cluster/server/a/node[0]/port", "1"}};

// cluster / {label, server / {name, user, node[] / port}}, where `name` is the primary key or a plain field
config_space server_space(const schema_element &name)
{
    const anchor cluster = anchor::keyspace("cluster");
    const anchor server  = anchor::keyspace("cluster/server");
    return sealed_space({element("cluster", anchor::root()), element("label", cluster), element("server", cluster), name, element("user", server),
                         repeated_element("node", server), element("port", anchor::keyspace("cluster/server/node"))});
}

config loaded(const values &content, const schema_element &name = primary_key_element("name", anchor::keyspace("cluster/server")))
{
    load_result result = load_values(server_space(name), content);
    REQUIRE(result);
    return std::move(result).value();
}

std::string text_of(const expected<std::string, error> &rendered) { return rendered ? *rendered : std::string(to_string(rendered.error().code)); }

std::string flags_of(const config &from, const std::string &anchored_at = {})
{
    return text_of(argv::render_document(from, {}, anchored_at.empty() ? key_path() : key_path::parse(anchored_at).value()));
}

}

// docs/cli-grammar.md, "Flat replay and repeated anchors".
TEST_CASE("a configuration that selects no instance gets no key flag", "[schema][strain][replay]")
{
    CHECK(flags_of(loaded({{"cluster/server[0]/user", "u"}, {"cluster/server[1]/user", "v"}})) == "--cluster-server[0]-user=u\n--cluster-server[1]-user=v\n");
    CHECK(flags_of(loaded({{"cluster/server/user", "u"}})) == "--cluster-server-user=u\n");
    CHECK(flags_of(loaded({{"cluster/label", "l"}})) == "--cluster-label=l\n");
    CHECK(flags_of(loaded({{"cluster/server/user", "u"}}, element("name", anchor::keyspace("cluster/server")))) == "--cluster-server-user=u\n");
    CHECK(flags_of(config::from_values({{"cluster/server/user", "u"}}).value()) == "--cluster-server-user=u\n");
}

// docs/cli-grammar.md, "Flat replay and repeated anchors".
TEST_CASE("only the ordinal of the container that holds the primary key is written in brackets", "[schema][strain][replay]")
{
    const values content{{"cluster/server[0]/node[1]/port", "1"}, {"cluster/server[0]/user", "u"}};
    CHECK(flags_of(loaded({{"cluster/server[0]/node[0]/port", "1"}, {"cluster/server[0]/user", "u"}})) ==
          "--cluster-server[0]-node-0-port=1\n--cluster-server[0]-user=u\n");
    CHECK(flags_of(loaded(content), "cluster") == "--server[0]-node-1-port=1\n--server[0]-user=u\n");
    CHECK(flags_of(loaded(content), "cluster/server[0]") == "--node-1-port=1\n--user=u\n");
    CHECK(flags_of(config::from_values({content.begin(), content.end()}).value()) == "--cluster-server-0-node-1-port=1\n--cluster-server-0-user=u\n");
}

TEST_CASE("a key that a layer wrote is rendered once, and one whose target is absent not at all", "[schema][strain][replay]")
{
    CHECK(flags_of(loaded({{"cluster/server/a/name", "a"}, {"cluster/server/a/user", "u"}})) == "--cluster-server-name=a\n--cluster-server-user=u\n");
    CHECK(flags_of(loaded({{"cluster/server/a/user", "u"}, {"cluster/server/name", "a"}})) == "--cluster-server-name=a\n--cluster-server-user=u\n");
    CHECK(flags_of(loaded({{"cluster/server/${rel:label}/user", "u"}})) == "--cluster-server-user=u\n");
}

TEST_CASE("an anchor holds the key flag only where it holds the key field", "[schema][strain][replay]")
{
    const config from = loaded(server_a);
    CHECK(flags_of(from, "cluster/server") == "--name=a\n--node-0-port=1\n--user=ua\n");
    CHECK(flags_of(from, "cluster/server/node") == "--0-port=1\n");
    CHECK(flags_of(from, "cluster/label").empty());
    CHECK(flags_of(from, "cluster/server/name") == "malformed_source");
}

TEST_CASE("a name with a line break has no flag, so the rendering fails", "[schema][strain][replay]")
{
    CHECK(flags_of(loaded({{"cluster/server/a\nb/user", "u"}})) == "malformed_source");
    CHECK(flags_of(loaded({{"cluster/server/a=b/user", "u"}})) == "--cluster-server-name=a=b\n--cluster-server-user=u\n");
}

// A load holds the name that a path gives against no value that the key field allows, so only a renderer can refuse it.
TEST_CASE("a server whose name its key field does not allow is not rendered, and its flags would be refused on replay", "[schema][strain][replay]")
{
    schema_element name = primary_key_element("name", anchor::keyspace("cluster/server"));
    name.allowed_values = {"b", "c"};
    const values content{{"cluster/server/a/user", "u"}};
    const config from = loaded(content, name);
    for(const expected<std::string, error> &rendered : {argv::render_document(from), env::render_document(from)})
    {
        REQUIRE_FALSE(rendered);
        CHECK(rendered.error().code == errc::malformed_source);
        CHECK(rendered.error().message.starts_with("flat render: key 'cluster/server/name' does not take the name 'a' of the selected instance: "
                                                   "field 'cluster/server/name' value 'a' is not one of the allowed values"));
    }
    const argv_source flags(std::vector<std::string>{"--cluster-server-name=a", "--cluster-server-user=u"});
    const load_result replayed = load_config(server_space(name), source_stack(runtime_source(content), flags));
    REQUIRE_FALSE(replayed);
    CHECK(replayed.error().code == errc::schema_violation);
    CHECK(replayed.error().message.find("field 'cluster/server/name' value 'a' is not one of the allowed values") != std::string::npos);
}

TEST_CASE("the flat artifacts name a server whose key no layer wrote, and the configuration does not", "[schema][strain][replay]")
{
    const config from = loaded(server_a);
    CHECK(outcome(load_values(server_space(primary_key_element("name", anchor::keyspace("cluster/server"))), server_a)) ==
          "loaded cluster/server/node[0]/port=1 cluster/server/user=ua");
    CHECK(from.keys() == std::vector<std::string>{"cluster/server/node[0]/port", "cluster/server/user"});
    CHECK(from.size() == 2);
    CHECK_FALSE(from.contains("cluster/server/name"));
    CHECK(from.degradations().empty());
    CHECK(flags_of(from) == "--cluster-server-name=a\n--cluster-server-node-0-port=1\n--cluster-server-user=ua\n");
    CHECK(text_of(env::render_document(from)) == "cluster/server/name=a\ncluster/server/node[0]/port=1\ncluster/server/user=ua\n");
}

TEST_CASE("a copy and the target of a move render the flags of the original", "[schema][strain][replay]")
{
    const std::vector<std::pair<values, std::string>> rows{
            {server_a, "--cluster-server-name=a\n--cluster-server-node-0-port=1\n--cluster-server-user=ua\n"},
            {{{"cluster/server[0]/node[0]/port", "1"}}, "--cluster-server[0]-node-0-port=1\n"}};
    for(const auto &[content, flags] : rows)
    {
        config       from = loaded(content);
        const config copy = from;
        CHECK(flags_of(copy) == flags);
        config assigned = config::from_values({}).value();
        assigned        = copy;
        CHECK(flags_of(assigned) == flags);
        CHECK(flags_of(config(std::move(from))) == flags);
    }
}
