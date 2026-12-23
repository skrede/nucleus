#ifndef HPP_GUARD_NUCLEUS_TESTS_ARGV_PLAIN_ORDINAL_TEST_SUPPORT_H
#define HPP_GUARD_NUCLEUS_TESTS_ARGV_PLAIN_ORDINAL_TEST_SUPPORT_H

#include "known_failing/load_test_support.h"

#include "nucleus/strain_scope.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"
#include "nucleus/schema/identity_group.h"

#include "nucleus/argv/argv_source.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

namespace nucleus::plain_ordinal_test {

using values = std::vector<std::pair<std::string, std::string>>;

inline constexpr strain_scope_policy until_next = strain_scope_policy::container_open_until_next_strain;
inline constexpr strain_scope_policy policies[] = {strain_scope_policy::file_level, strain_scope_policy::space_open_container_closed, until_next};

// cluster / node[] / {label, port, tag[], hop[] / via}, server (keyed by name) / {user (unique), route[] / {id, port, method, hop[] / via}}
inline config_space ordinal_space(merge_mode routes = merge_mode::replace_by_ordinal)
{
    const anchor         node   = anchor::keyspace("cluster/node");
    const anchor         server = anchor::keyspace("cluster/server");
    const anchor         route  = anchor::keyspace("cluster/server/route");
    config_space_builder builder;
    for(const schema_element &each : {element("cluster", anchor::root()), repeated_element("node", anchor::keyspace("cluster")), element("label", node), element("port", node),
                                      repeated_element("tag", node), repeated_element("hop", node), element("via", anchor::keyspace("cluster/node/hop")),
                                      element("server", anchor::keyspace("cluster")), primary_key_element("name", server), unique_element("user", server),
                                      merging(repeated_element("route", server), routes), element("id", route), element("port", route), element("method", route),
                                      repeated_element("hop", route), element("via", anchor::keyspace("cluster/server/route/hop"))})
        REQUIRE(builder.register_element(each));
    if(routes != merge_mode::replace_by_ordinal)
        REQUIRE(builder.register_identity_group(identity_group("routes", server).members({"route"}).field("id")));
    return builder_result_test::built(builder);
}

inline source_handle runtime_layer(values content)
{
    for(auto &[path, text] : content)
        path.insert(0, "cluster/");
    return source_handle(runtime_source(std::move(content)));
}

inline source_handle argv_layer(std::vector<std::string> flags) { return source_handle(argv_source(std::move(flags))); }

inline std::string without(std::string text, const std::string &part)
{
    for(std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at))
        text.erase(at, part.size());
    return text;
}

// The outcome with every path shown below `cluster/server/` or `cluster/`.
template<typename... Layers>
std::string loaded(const config_space &space, const load_options &options, Layers... layers)
{
    source_stack stack;
    (stack.push_back(std::move(layers)), ...);
    const load_result result = load_config(space, stack, options);
    if(!result)
        return known_failing::outcome_with_reason(result);
    return without(without(known_failing::outcome(result), "cluster/server/"), "cluster/");
}

}

#endif
