#ifndef HPP_GUARD_NUCLEUS_TESTS_SCHEMA_KEY_VERDICT_SUPPORT_H
#define HPP_GUARD_NUCLEUS_TESTS_SCHEMA_KEY_VERDICT_SUPPORT_H

#include "schema/artifact_replay_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/capability.h"
#include "nucleus/config_space.h"

#include "nucleus/argv/argv_emitter.h"

#include "nucleus/keyspace/entry.h"
#include "nucleus/keyspace/value.h"
#include "nucleus/keyspace/key_path.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/config_source.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstddef>

namespace nucleus::key_verdict_test {

using namespace artifact_replay_test;

// A cluster whose one server a load selects, as a source and as the document that names the server. A server without fields holds
// the empty element `tls` and no value. An empty refusal means that the key field takes the name.
struct selected_server
{
    std::string name;
    values      fields;
    std::string peer;
    std::string mode;
    std::string refusal;

    capability_descriptor capabilities() const { return {capability::nesting, capability::duplicate_keys, capability::ordering}; }

    config_source_result pull() const
    {
        const std::string   at = "cluster/server/" + name + "/";
        config_source_batch batch;
        const auto          add = [&](const std::string &path, value held)
        { batch.entries.push_back(make_entry(path, std::move(held), capabilities())); };
        if(fields.empty())
            add(at + "tls", value::empty_element());
        else
            add(at + "node[0]/at", value::owned("1"));
        for(const auto &[field, text] : fields)
            add(at + field, value::owned(text));
        if(!peer.empty())
            add("cluster/peer[0]/name", value::owned(peer));
        if(!mode.empty())
            add("cluster/mode", value::owned(mode));
        return batch;
    }

    std::string document(const std::string &opening) const
    {
        std::string text = "<cluster>" + opening + (fields.empty() ? "<tls/>" : "<node><at>1</at></node>");
        for(const auto &[field, held] : fields)
            if(field != "name")
                text += "<" + field + ">" + held + "</" + field + ">";
        text += "</server>";
        if(!peer.empty())
            text += "<peer><name>" + peer + "</name></peer>";
        if(!mode.empty())
            text += "<mode>" + mode + "</mode>";
        return text + "</cluster>";
    }

    // What the emitter of the format would have to write, the flat formats over the source.
    std::string written_by_hand(artifact form) const
    {
        switch(form)
        {
            case artifact::argv:      return "--cluster-server-name=" + name;
            case artifact::env:       return "cluster/server/name=" + name;
            case artifact::xml:       return document("<server name=\"" + name + "\">");
            case artifact::blind_xml: return document("<server><name>" + name + "</name>");
        }
        return {};
    }
};

// The emitter and the load of the artifact written by hand have to agree, and both with the stated refusal.
inline void check_verdict(artifact form, const config_space &space, const selected_server &server)
{
    const load_options options{.selection = server.name};
    const load_result  loaded = load_config(space, source_stack{server}, options);
    content            wanted = content_of(loaded);
    wanted.insert_or_assign("cluster/server/name", server.name);
    const load_result by_hand = replayed(form, server.written_by_hand(form), source_handle(server), space, options);
    const rendering   text    = rendered(form, *loaded, space);
    if(!server.refusal.empty())
    {
        check_refused(by_hand, errc::schema_violation, server.refusal);
        check_key_refused(text, server.name, by_hand.error().message);
        return;
    }
    CHECK(content_of(by_hand) == wanted);
    REQUIRE(text);
    CHECK(content_of(replayed(form, *text, source_handle(server), space, options)) == wanted);
}

inline void check_flags_beneath_the_key(const config_space &space, const selected_server &server)
{
    const load_result loaded = load_config(space, source_stack{server}, {.selection = server.name});
    REQUIRE(loaded);
    CHECK(argv::render_document(*loaded, {}, key_path::parse("cluster/server/node").value()).value() == (server.fields.empty() ? "" : "--0-at=1\n"));
}

inline void check_verdicts(const std::string &rule, const config_space &space, const std::vector<selected_server> &servers)
{
    for(std::size_t i = 0; i < servers.size(); ++i)
    {
        for(const artifact form : every_artifact)
            DYNAMIC_SECTION(rule << ", server " << i << ", artifact " << static_cast<int>(form))
            {
                check_verdict(form, space, servers[i]);
            }
        DYNAMIC_SECTION(rule << ", server " << i << ", flags beneath the key")
        {
            check_flags_beneath_the_key(space, servers[i]);
        }
    }
}

}

#endif
