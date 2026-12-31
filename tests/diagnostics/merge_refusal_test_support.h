#ifndef HPP_GUARD_NUCLEUS_TESTS_DIAGNOSTICS_MERGE_REFUSAL_TEST_SUPPORT_H
#define HPP_GUARD_NUCLEUS_TESTS_DIAGNOSTICS_MERGE_REFUSAL_TEST_SUPPORT_H

#include "argv/override_ordinal_test_support.h"

#include "nucleus/config.h"
#include "nucleus/capability.h"
#include "nucleus/config_space.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/value.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/config_source.h"
#include "nucleus/config_source/source_handle.h"

#include <string>
#include <cstddef>
#include <utility>

namespace nucleus::message_test {

using override_ordinal_test::node_space;
using override_ordinal_test::runtime_layer;
using override_ordinal_test::values;

// Stands in for argv, which would split a text at its dashes: no duplicate keys, and a plain ordinal is an override.
struct flag_source
{
    values content;

    static capability_descriptor capabilities() { return {}; }

    std::size_t anchor_depth() const { return 0; }

    config_source_result pull() const
    {
        config_source_batch batch;
        for(const auto &[path, text] : content)
            batch.entries.push_back(make_entry(path, value::owned(text), capabilities()));
        return batch;
    }
};

inline source_handle flag_layer(values content)
{
    for(auto &[path, text] : content)
        path.insert(0, "cluster/");
    return source_handle(flag_source{std::move(content)});
}

template<typename... Layers>
std::string refusal(const config_space &space, const load_options &options, Layers... layers)
{
    source_stack stack;
    (stack.push_back(std::move(layers)), ...);
    const load_result result = load_config(space, stack, options);
    return result ? "" : result.error().message;
}

}

#endif
