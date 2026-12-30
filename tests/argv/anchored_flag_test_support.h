#ifndef HPP_GUARD_NUCLEUS_TESTS_ARGV_ANCHORED_FLAG_TEST_SUPPORT_H
#define HPP_GUARD_NUCLEUS_TESTS_ARGV_ANCHORED_FLAG_TEST_SUPPORT_H

#include "known_failing/load_test_support.h"

#include "nucleus/config_space.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/multispace_argv_source.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/keyspace/key_path.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <utility>

namespace nucleus::anchored_flag_test {

using known_failing::outcome_with_reason;

using values = std::vector<std::pair<std::string, std::string>>;

enum class reader : std::uint8_t
{
    argv,
    recognizing_argv,
    multispace,
    recognizing_multispace,
};

inline constexpr reader readers[] = {reader::argv, reader::recognizing_argv, reader::multispace, reader::recognizing_multispace};

// cluster / node[] / {label, port, tag[], box / v, way[] / {via, cost}}, server (keyed by name) / {host, port, tls / on, node[] / {label, x}}
inline config_space cluster_space()
{
    const anchor cluster     = anchor::keyspace("cluster");
    const anchor node        = anchor::keyspace("cluster/node");
    const anchor way         = anchor::keyspace("cluster/node/way");
    const anchor server      = anchor::keyspace("cluster/server");
    const anchor server_node = anchor::keyspace("cluster/server/node");
    return known_failing::sealed_space({element("cluster", anchor::root()), repeated_element("node", cluster), element("label", node), element("port", node),
                                        repeated_element("tag", node), element("box", node), element("v", anchor::keyspace("cluster/node/box")), repeated_element("way", node),
                                        element("via", way), element("cost", way), element("server", cluster), primary_key_element("name", server), element("host", server),
                                        element("port", server), element("tls", server), element("on", anchor::keyspace("cluster/server/tls")), repeated_element("node", server),
                                        element("label", server_node), element("x", server_node)});
}

template<typename Source>
source_handle anchored(Source flags, const std::string &anchored_at, const config_space *recognizing)
{
    flags.anchor_at(key_path::parse(anchored_at).value());
    if(recognizing != nullptr)
        flags.recognize_with(recognizer_of(*recognizing));
    return source_handle(std::move(flags));
}

// `flags` are written without their leading dashes.
inline source_handle flags_beneath(const config_space &space, reader by, const std::string &anchored_at, const std::vector<std::string> &flags)
{
    const bool               multispace  = by == reader::multispace || by == reader::recognizing_multispace;
    const config_space      *recognizing = by == reader::recognizing_argv || by == reader::recognizing_multispace ? &space : nullptr;
    std::vector<std::string> args;
    for(const std::string &flag : flags)
        args.push_back((multispace ? "--main-" : "--") + flag);
    if(!multispace)
        return anchored(argv_source(std::move(args)), anchored_at, recognizing);
    multispace_argv_source source(std::move(args));
    source.register_space("main");
    auto view = source.for_space("main");
    REQUIRE(view);
    return anchored(std::move(view).value(), anchored_at, recognizing);
}

inline source_handle from_root(const std::string &flag) { return source_handle(argv_source({"--" + flag})); }

template<typename... Layers>
std::string loaded(const config_space &space, const load_options &options, const values &base, Layers... layers)
{
    source_stack stack{runtime_source(base)};
    (stack.push_back(std::move(layers)), ...);
    return outcome_with_reason(load_config(space, stack, options));
}

// A source of the host's own that hands out what an argv source reads.
struct host_flags
{
    argv_source flags;

    static capability_descriptor capabilities() { return argv_source::capabilities(); }

    config_source_result pull() { return flags.pull(); }
};

inline host_flags wrapped(const std::string &anchored_at, const std::string &flag)
{
    argv_source flags({"--" + flag});
    flags.anchor_at(key_path::parse(anchored_at).value());
    return {std::move(flags)};
}

}

#endif
