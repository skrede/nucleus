#include "support/locale_test_support.h"
#include "support/builder_result_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/capability.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/utility/display_controls.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/config_source.h"
#include "nucleus/config_source/source_handle.h"
#include "nucleus/config_source/inherit_declaration.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <utility>

namespace {

// Never valid in UTF-8.
const std::string wrong_name = "\xff.conf";

struct named_document
{
    std::string name;
    std::string parent;

    nucleus::capability_descriptor capabilities() const { return {nucleus::capability::nesting}; }

    nucleus::inherit_declaration inheritance() const
    {
        if(parent.empty())
            return {};
        return {nucleus::inherit_declaration::kind::parent_path, parent};
    }

    nucleus::config_source_result pull()
    {
        if(name.ends_with(wrong_name))
            return nucleus::unexpected(nucleus::config_source_error{nucleus::errc::unreadable_source, "not found"});
        return nucleus::config_source_batch{};
    }
};

// Every document but the one of the wrong name declares `parent`. The MSVC library converts a name from UTF-8 under this
// locale, where other libraries keep the bytes.
nucleus::load_result load_in_utf8(std::vector<std::string> paths, const std::string &parent)
{
    const nucleus::locale_test::character_locale_guard guard(".UTF-8");
    nucleus::config_space_builder                      builder;
    REQUIRE(builder.register_element(nucleus::element("host", nucleus::anchor::root())));
    nucleus::load_options options;
    options.document_paths = std::move(paths);
    options.make_document  = [&parent](const std::string &path)
    { return nucleus::source_handle(named_document{path, path.ends_with(wrong_name) ? "" : parent}); };
    return nucleus::load_config(nucleus::builder_result_test::built(builder), nucleus::source_stack{}, options);
}

void check_unreadable(const nucleus::load_result &result, [[maybe_unused]] const std::string &unconvertible, [[maybe_unused]] const std::string &not_found)
{
    REQUIRE_FALSE(result);
    CAPTURE(result.error().message);
#if defined(_WIN32)
    CHECK(result.error().code == nucleus::errc::unreadable_source);
    CHECK(result.error().message == unconvertible);
#elif !defined(__APPLE__)
    // On macOS the file system may refuse to look the name up, which is another error.
    CHECK(result.error().code == nucleus::errc::unreadable_source);
    CHECK(result.error().message == not_found);
#endif
}

}

TEST_CASE("a requested document whose path cannot be converted is an unreadable file", "[chain]")
{
    const std::string unconvertible = "the document path '" + nucleus::detail::displayed_text(wrong_name) + "' cannot be converted to a file name";
    const std::string not_found     = "inheritance chain: source '" + wrong_name + "': not found";
    check_unreadable(load_in_utf8({wrong_name}, ""), unconvertible, not_found);
    check_unreadable(load_in_utf8({"a.conf", wrong_name}, ""), unconvertible, not_found);
}

TEST_CASE("an inherited document whose path cannot be converted is an unreadable file, with its chain named", "[chain]")
{
    for(const std::string directory : {"", "base/"})
    {
        const std::string unconvertible = "inheritance chain: source 'site/a.conf': the document path '" + directory + nucleus::detail::displayed_text(wrong_name) + "' cannot be converted to a file name";
        const std::string not_found     = "inheritance chain: source 'site/" + directory + wrong_name + "': not found";
        check_unreadable(load_in_utf8({"site/a.conf"}, directory + wrong_name), unconvertible, not_found);
    }
}
