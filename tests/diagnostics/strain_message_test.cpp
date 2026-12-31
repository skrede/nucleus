#include "diagnostics/message_row.h"
#include "diagnostics/merge_refusal_test_support.h"

#include "known_failing/load_test_support.h"

#include "nucleus/capability.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/config_source.h"
#include "nucleus/config_source/source_handle.h"
#include "nucleus/config_source/inherit_declaration.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

using namespace nucleus;
using namespace nucleus::message_test;

namespace {

// Declares the server `reopened` open again unless that is empty.
struct server_document
{
    runtime_source content;
    std::string    reopened;

    static capability_descriptor capabilities() { return runtime_source::capabilities(); }

    config_source_result pull()
    {
        config_source_result pulled = content.pull();
        if(pulled && !reopened.empty())
            pulled.value().dispositions.push_back({"cluster/server", reopened, extend_strength::wide});
        return pulled;
    }
};

std::string selecting(const std::string &selection, values content)
{
    return refusal(node_space(), {.selection = selection}, runtime_layer(std::move(content)));
}

std::string from_documents(std::vector<std::string> paths, const server_document &document)
{
    return refusal(node_space(), {.document_paths = std::move(paths), .make_document = [&document](const std::string &)
                                  { return source_handle(server_document(document)); }});
}

}

TEST_CASE("a selection that names no instance is shown", "[diagnostics]")
{
    check_rows({{"strain: a selection without a primary key", [](const std::string &text)
                 { return refusal(known_failing::sealed_space({element("a", anchor::root())}), {.selection = text}); }, 0, reaching::any_text},
                {"strain: a selection where no instance is held", [](const std::string &text)
                 { return selecting(text, {{"node[0]/port", "1"}}); }, 0, reaching::any_text},
                {"strain: a selection that matches no instance", [](const std::string &text)
                 { return selecting(text, {{"server/a/host", "h"}}); }, 0, reaching::any_text}});
}

TEST_CASE("the instances that a message lists are shown", "[diagnostics]")
{
    check_rows({{"strain: an instance listed for a selection", [](const std::string &text)
                 { return selecting("b", {{"server/a/host", "h"}, {"server/" + text + "/host", "i"}}); }, 0, reaching::any_text},
                {"strain: no selection among several instances", [](const std::string &text)
                 { return refusal(node_space(), {}, runtime_layer({{"server/a/host", "h"}, {"server/" + text + "/host", "i"}})); }, 0, reaching::any_text}});
    CHECK(selecting("c", {{"server/a\n/host", "h"}, {"server/b/host", "i"}}).ends_with("available: 'a\\n', 'b'"));
}

TEST_CASE("an instance that a document opens again is shown", "[diagnostics]")
{
    check_rows({{"strain: an instance opened again without an extend", [](const std::string &text)
                 { return from_documents({"base", "derived"}, {runtime_source({{"cluster/server/" + text + "/host", "h"}}), ""}); }, 0, reaching::any_text},
                {"strain: an extend without a base", [](const std::string &text)
                 { return from_documents({"derived"}, {runtime_source({{"cluster/server/" + text + "/host", "h"}}), text}); }, 0, reaching::any_text}});
}

TEST_CASE("a unique value held twice is shown", "[diagnostics]")
{
    check_rows({{"strain: a unique value held twice", [](const std::string &text)
                 { return selecting("a", {{"server/a/user", text}, {"server/b/user", text}}); }, 0, reaching::any_text}});
}
