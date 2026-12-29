#ifndef HPP_GUARD_NUCLEUS_TESTS_SCHEMA_ARTIFACT_REPLAY_SUPPORT_H
#define HPP_GUARD_NUCLEUS_TESTS_SCHEMA_ARTIFACT_REPLAY_SUPPORT_H

#include "known_failing/load_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/env/env_emitter.h"

#include "nucleus/xml/xml_source.h"
#include "nucleus/xml/xml_emitter.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/argv_emitter.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <map>
#include <array>
#include <string>
#include <vector>
#include <cstddef>
#include <sstream>
#include <utility>

namespace nucleus::artifact_replay_test {

using known_failing::load_values;
using known_failing::outcome_with_reason;
using known_failing::sealed_space;

using values    = std::vector<std::pair<std::string, std::string>>;
using content   = std::map<std::string, std::string>;
using rendering = expected<std::string, error>;

enum class artifact
{
    argv,
    env,
    xml,
    blind_xml,
};

inline constexpr std::array flat_artifacts{artifact::argv, artifact::env};
inline constexpr std::array xml_artifacts{artifact::xml, artifact::blind_xml};
inline constexpr std::array every_artifact{artifact::argv, artifact::env, artifact::xml, artifact::blind_xml};

// The container of `key` / {<key>, user (unique), port, node[] / at}, where the container is `server`, at the root or in `cluster`.
inline config_space server_space(const schema_element &key)
{
    const anchor                server = key.at;
    std::vector<schema_element> elements{key, unique_element("user", server), element("port", server), repeated_element("node", server),
                                         element("at", anchor::keyspace(key.container().str() + "/node"))};
    elements.insert(elements.begin(), element("server", key.container().size() == 1 ? anchor::root() : anchor::keyspace("cluster")));
    if(key.container().size() > 1)
        elements.insert(elements.begin(), element("cluster", anchor::root()));
    return sealed_space(elements);
}

inline schema_element key_of_server(const std::string &name = "name") { return primary_key_element(name, anchor::keyspace("cluster/server")); }

inline rendering rendered(artifact form, const config &from, const config_space &space, const std::string &space_name = "")
{
    switch(form)
    {
        case artifact::argv:      return argv::render_document(from);
        case artifact::env:       return env::render_document(from);
        case artifact::xml:       return xml::render_document(from, space, space_name);
        case artifact::blind_xml: return xml::render_document_schema_blind(from, space_name);
    }
    return std::string();
}

inline source_handle flat_layer(artifact form, const std::string &text, const config_space &space)
{
    std::vector<std::string> flags;
    values                   entries;
    std::istringstream       lines(text);
    for(std::string line; std::getline(lines, line);)
    {
        const std::size_t split = line.find('=');
        entries.emplace_back(line.substr(0, split), line.substr(split + 1));
        flags.push_back(std::move(line));
    }
    if(form == artifact::env)
        return source_handle(runtime_source(std::move(entries)));
    argv_source source(std::move(flags));
    source.recognize_with(recognizer_of(space));
    return source_handle(std::move(source));
}

// An XML document stands in place of the base, a flat artifact over it.
inline load_result replayed(artifact form, const std::string &text, source_handle base, const config_space &space, const load_options &options = {})
{
    if(form == artifact::xml || form == artifact::blind_xml)
        return load_config(space, source_stack{xml_source::from(xml_source_options::of_string(text))}, options);
    return load_config(space, source_stack(std::move(base), flat_layer(form, text, space)), options);
}

inline load_result replayed(artifact form, const std::string &text, const values &base, const config_space &space, const load_options &options = {})
{
    return replayed(form, text, source_handle(runtime_source(base)), space, options);
}

inline content content_of(const load_result &result)
{
    INFO(outcome_with_reason(result));
    REQUIRE(result);
    content held;
    for(const std::string &key : result->keys())
        held.emplace(key, result->get(key).value_or("no value"));
    return held;
}

inline void check_refused(const load_result &result, errc code, const std::string &reason)
{
    INFO(outcome_with_reason(result));
    REQUIRE_FALSE(result);
    CHECK(result.error().code == code);
    CHECK(result.error().message.find(reason) != std::string::npos);
}

// `key_of_server` does not take `name`, and the artifact says why.
inline void check_key_refused(const rendering &text, const std::string &name, const std::string &reason)
{
    CAPTURE(name, reason);
    REQUIRE_FALSE(text);
    INFO(text.error().message);
    CHECK(text.error().code == errc::malformed_source);
    CHECK(text.error().message.find("key 'cluster/server/name'") != std::string::npos);
    CHECK(text.error().message.find("the name '" + name + "' of the selected instance") != std::string::npos);
    CHECK(text.error().message.find(reason) != std::string::npos);
}

}

#endif
