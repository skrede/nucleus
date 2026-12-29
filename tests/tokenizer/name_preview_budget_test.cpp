#include "known_failing/load_test_support.h"

#include "nucleus/config_space.h"
#include "nucleus/strain_scope.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <string>
#include <vector>
#include <cstddef>
#include <utility>

using namespace nucleus;
using namespace nucleus::known_failing;

namespace {

const std::string thousand(1000, 'x');

// The second document names no instance, so a preview has to resolve its name to tell which instance the content belongs to.
source_handle document(const std::string &path)
{
    static const std::map<std::string, std::vector<std::pair<std::string, std::string>>> entries{
            {"first", {{"cluster/server/a/user", "1"}}},
            {"second", {{"cluster/server/name", "${rel:port}"}, {"cluster/server/host", "1"}}},
            {"third", {{"cluster/server/" + thousand + "/port", thousand}, {"cluster/server/" + thousand + "/user", "${rel:host}"}}}};
    return source_handle(runtime_source(entries.at(path)));
}

std::string loaded_with(std::size_t byte_ceiling)
{
    const anchor       below_server = anchor::keyspace("cluster/server");
    const config_space servers      = sealed_space({element("cluster", anchor::root()), element("server", anchor::keyspace("cluster")), primary_key_element("name", below_server),
                                                    element("port", below_server), element("host", below_server), unique_element("user", below_server)});
    load_options       options;
    options.selection             = "a";
    options.scope                 = strain_scope_policy::file_level;
    options.document_paths        = {"first", "second", "third"};
    options.make_document         = document;
    options.expansion_byte_budget = byte_ceiling;
    source_stack stack;
    return outcome_with_reason(load_config(servers, stack, options));
}

}

TEST_CASE("the name of an instance that is not selected is previewed under the configured byte ceiling", "[tokenizer][byte-budget][unique]")
{
    const std::string duplicate = "layering_violation: unique field 'user' in container 'cluster/server' has duplicate value '1' across instances: 'a', '" + thousand + "'";
    CHECK(loaded_with(1000) == duplicate);
    CHECK(loaded_with(0) == duplicate);
    CHECK(loaded_with(999) == "loaded cluster/server/user=1");
}
