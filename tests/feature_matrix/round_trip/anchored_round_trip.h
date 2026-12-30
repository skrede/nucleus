#ifndef HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_ROUND_TRIP_ANCHORED_ROUND_TRIP_H
#define HPP_GUARD_NUCLEUS_TESTS_FEATURE_MATRIX_ROUND_TRIP_ANCHORED_ROUND_TRIP_H

#include "feature_matrix/round_trip/artifact.h"
#include "feature_matrix/round_trip/round_trip.h"

#include "feature_matrix/axes.h"
#include "feature_matrix/verdict.h"
#include "feature_matrix/cell_load.h"
#include "feature_matrix/schema_factory.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/argv/argv_source.h"
#include "nucleus/argv/argv_emitter.h"

#include "nucleus/keyspace/key_path.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_handle.h"

#include <set>
#include <string>
#include <vector>
#include <utility>
#include <iterator>
#include <algorithm>

namespace nucleus::feature_matrix {

inline std::vector<cell> argv_cells(const std::vector<cell> &cells)
{
    std::vector<cell> picked;
    std::ranges::copy_if(cells, std::back_inserter(picked), [](const cell &at)
                         { return at.artifact == artifact_kind::argv; });
    return picked;
}

inline key_path without_ordinals(const key_path &path)
{
    std::vector<std::string> segments;
    for(const std::string &segment : path.segments())
        segments.emplace_back(key_path::base_name(segment));
    return key_path(std::move(segments));
}

// The containers around the loaded keys, by the text of each with its ordinals and without them.
inline std::set<std::string> anchors_of(const config &loaded)
{
    std::set<std::string> anchors;
    for(const std::string &key : loaded.keys())
        for(key_path at = key_path::parse(key).value().parent(); !at.empty(); at = at.parent())
            anchors.insert({at.str(), without_ordinals(at).str()});
    return anchors;
}

// Only an ordinal that the anchor leaves out is a reason to write no flags.
inline bool leaves_an_ordinal_out(const key_path &anchor, const config &loaded, const error &refusal)
{
    const std::set<std::string> concrete  = anchors_of(loaded);
    const bool                  shortened = std::ranges::any_of(concrete, [&anchor](const std::string &each)
                                                                { return each != anchor.str() && without_ordinals(key_path::parse(each).value()).str() == anchor.str(); });
    return shortened && refusal.code == errc::malformed_source && refusal.message.find("beneath the anchor '" + anchor.str() + "' no flag can name '") != std::string::npos;
}

inline load_result replay_beneath(const cell &at, const config_space &space, const key_path &anchor, const std::string &artifact, bool recognized)
{
    argv_source flags(lines_of(artifact));
    flags.anchor_at(anchor);
    if(recognized)
        flags.recognize_with(recognizer_of(space));
    source_stack stack = overlay_stack(at, space);
    stack.push_back(source_handle(std::move(flags)));
    return load_config(space, stack, layered_options(at));
}

inline verdict survives_beneath(const cell &at, const config_space &space, const config &loaded, const key_path &anchor)
{
    const expected<std::string, error> artifact = argv::render_document(loaded, {}, anchor);
    if(!artifact)
        return leaves_an_ordinal_out(anchor, loaded, artifact.error()) ? holds() : refused(outcome::refused_emit, artifact.error());
    for(const bool recognized : {true, false})
    {
        const load_result reloaded = replay_beneath(at, space, anchor, *artifact, recognized);
        if(!reloaded)
            return refused(outcome::refused_reload, reloaded.error());
        if(verdict content = same_content(loaded, *reloaded); content.result != outcome::holds)
            return content;
    }
    return holds();
}

inline verdict survives_beneath_every_anchor(const cell &at)
{
    const expected<config_space, error> space = space_of(at);
    if(!space)
        return refused(outcome::refused_schema, space.error());
    const load_result loaded = load_cell(at, *space);
    if(!loaded)
        return refused(outcome::refused_load, loaded.error());
    for(const std::string &anchored_at : anchors_of(*loaded))
        if(verdict seen = survives_beneath(at, *space, *loaded, key_path::parse(anchored_at).value()); seen.result != outcome::holds)
        {
            seen.reason.insert(0, "beneath '" + anchored_at + "': ");
            return seen;
        }
    return holds();
}

}

#endif
