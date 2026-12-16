#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_ROUND_TRIP_ARTIFACT_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_ROUND_TRIP_ARTIFACT_H

#include "feature_matrix/axes.h"
#include "feature_matrix/cell_load.h"
#include "feature_matrix/document_factory.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/env/env_emitter.h"

#include "nucleus/xml/xml_emitter.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/argv_emitter.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <string>
#include <vector>
#include <cstddef>
#include <sstream>
#include <utility>

namespace nucleus::feature_matrix {

inline expected<std::string, error> emit_artifact(const cell &at, const config &loaded, const config_space &space)
{
    switch(at.artifact)
    {
        case artifact_kind::xml:  return xml::render_document(loaded, space, space_name(at));
        case artifact_kind::env:  return env::render_document(loaded);
        case artifact_kind::argv: return argv::render_document(loaded);
    }
    return std::string();
}

inline std::vector<std::string> lines_of(const std::string &artifact)
{
    std::vector<std::string> lines;
    std::istringstream       input(artifact);
    for(std::string line; std::getline(input, line);)
        lines.push_back(std::move(line));
    return lines;
}

// The artifact already holds the resolved strain, so nothing is selected.
inline load_result reload_xml(const cell &at, const std::string &artifact, const config_space &space)
{
    load_options options;
    options.document_paths = {"artifact.xml"};
    options.make_document  = [at, artifact](const std::string &)
    { return document_source(at, artifact); };
    return load_config(space, source_stack{}, options);
}

// The environment source reads variables, not a file of them, so the lines go in through the runtime source.
inline load_result reload_env(const std::string &artifact, const config_space &space)
{
    entries values;
    for(const std::string &line : lines_of(artifact))
    {
        const std::size_t split = line.find('=');
        values.emplace_back(line.substr(0, split), line.substr(split + 1));
    }
    return load_config(space, source_stack{runtime_source(std::move(values))});
}

// docs/api-using.md: flat output preserves "concrete repeated paths as replayable overlays over the same structural base".
inline load_result reload_argv(const cell &at, const std::string &artifact, const config_space &space)
{
    argv_source flags(lines_of(artifact));
    flags.recognize_with(recognizer_of(space));
    source_stack stack = overlay_stack(at, space);
    stack.push_back(source_handle(std::move(flags)));
    return load_config(space, stack, layered_options(at));
}

inline load_result reload_artifact(const cell &at, const std::string &artifact, const config_space &space)
{
    switch(at.artifact)
    {
        case artifact_kind::xml:  return reload_xml(at, artifact, space);
        case artifact_kind::env:  return reload_env(artifact, space);
        case artifact_kind::argv: return reload_argv(at, artifact, space);
    }
    return reload_env(artifact, space);
}

}

#endif
