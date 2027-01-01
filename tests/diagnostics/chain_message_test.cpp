#include "diagnostics/message_row.h"

#include "known_failing/load_test_support.h"

#include "support/locale_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/expected.h"
#include "nucleus/capability.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/resolve/document_path.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/config_source.h"
#include "nucleus/config_source/source_handle.h"
#include "nucleus/config_source/inherit_declaration.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <utility>

using namespace nucleus;
using namespace nucleus::message_test;

namespace {

// Declares `parent` unless that is empty, and fails with `failure` unless that is empty.
struct document
{
    std::string parent;
    std::string failure;

    static capability_descriptor capabilities() { return {}; }

    inherit_declaration inheritance() const
    {
        if(parent.empty())
            return {};
        return {inherit_declaration::kind::parent_path, parent};
    }

    config_source_result pull() const
    {
        if(failure.empty())
            return config_source_batch{};
        return nucleus::unexpected(config_source_error{errc::unreadable_source, failure});
    }
};

std::string load_refusal(const load_options &options)
{
    // The MSVC library reads the name of a document in the encoding of the locale.
    const locale_test::character_locale_guard guard(".UTF-8");
    const config_space                        space  = known_failing::sealed_space({element("a", anchor::root())});
    const load_result                         result = load_config(space, source_stack{}, options);
    return result ? "" : result.error().message;
}

std::string refusal(const std::string &path, const document &requested, const document &parent = {}, const std::string &rejected_for = "")
{
    load_options options;
    options.document_paths = {path};
    options.make_document  = [&](const std::string &opened)
    { return source_handle(document(opened == path ? requested : parent)); };
    options.inherit.admissibility = [&](const capability_descriptor &)
    { return rejected_for; };
    return load_refusal(options);
}

std::string refusal_without_factory(const std::string &path)
{
    load_options options;
    options.document_paths = {path};
    return load_refusal(options);
}

}

TEST_CASE("a document that fails shows its path and its error", "[diagnostics][chain]")
{
    check_rows({{"chain: the error of a document", [](const std::string &text)
                 { return refusal("a.conf", {.parent = "", .failure = text}); }, 0, reaching::any_text},
                {"chain: the path of a document that fails", [](const std::string &text)
                 { return refusal(text, {.parent = "", .failure = "failed"}); }, 0, reaching::any_text},
                {"chain: the error of a parent", [](const std::string &text)
                 { return refusal("a.conf", {.parent = "b.conf", .failure = ""}, {.parent = "", .failure = text}); }, 0, reaching::any_text}});
}

TEST_CASE("a parent that the host rejects shows its path and the reason", "[diagnostics][chain]")
{
    check_rows({{"chain: the reason for rejecting a parent", [](const std::string &text)
                 { return refusal("a.conf", {.parent = "b.conf", .failure = ""}, {}, text); }, 0, reaching::any_text},
                {"chain: the path of a rejected parent", [](const std::string &text)
                 { return refusal("a.conf", {.parent = text, .failure = ""}, {}, "rejected"); }, 0, reaching::path_text}});
}

TEST_CASE("a document path that cannot be followed is shown", "[diagnostics][chain]")
{
    check_rows({{"chain: a cycle", [](const std::string &text)
                 { return refusal(text, {.parent = text, .failure = ""}); }, 0, reaching::path_text},
                {"chain: a path without a parser factory", refusal_without_factory, 0, reaching::any_text},
                {"chain: a path that cannot be normalized", [](const std::string &text)
                 { return refusal(text + std::string(300, 'a'), {.parent = "", .failure = "failed"}); }, 0, reaching::any_text}});
}

// Only a library that converts the bytes of a path refuses the byte 0xff. Elsewhere the parent opens, and fails.
TEST_CASE("a document path that cannot be converted is shown", "[diagnostics][chain]")
{
    check_rows({{"chain: a parent whose path cannot be converted", [](const std::string &text)
                 { return refusal("a.conf", {.parent = text + "\xff", .failure = ""}, {.parent = "", .failure = "failed"}); }, 0, reaching::any_text},
                {"chain: a path that cannot be converted", [](const std::string &text)
                 { return unconvertible_path(text).message; }, 0, reaching::any_text}});
}
