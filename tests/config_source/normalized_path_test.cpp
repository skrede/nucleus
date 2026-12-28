#include "support/builder_result_test_support.h"

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/capability.h"
#include "nucleus/config_space.h"

#include "nucleus/schema/anchor.h"
#include "nucleus/schema/schema.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/config_source.h"
#include "nucleus/config_source/source_handle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <fstream>
#include <filesystem>
#include <system_error>

namespace {

struct empty_document
{
    nucleus::capability_descriptor capabilities() const { return {nucleus::capability::nesting}; }

    nucleus::config_source_result pull() { return nucleus::config_source_batch{}; }
};

nucleus::load_result load(const std::string &path)
{
    nucleus::config_space_builder builder;
    REQUIRE(builder.register_element(nucleus::element("host", nucleus::anchor::root())));
    nucleus::load_options options;
    options.document_paths = {path};
    options.make_document  = [](const std::string &)
    { return nucleus::source_handle(empty_document{}); };
    return nucleus::load_config(nucleus::builder_result_test::built(builder), nucleus::source_stack{}, options);
}

// A working directory of its own, named by U+4E00, which no Windows code page of a Western language holds.
class working_directory
{
public:
    working_directory()
            : m_previous(std::filesystem::current_path())
            , m_root(std::filesystem::temp_directory_path() / "nucleus_normalized_path_test")
    {
        std::filesystem::create_directories(m_root / u8"\u4E00");
        std::filesystem::current_path(m_root / u8"\u4E00");
    }

    ~working_directory()
    {
        std::error_code ignored;
        std::filesystem::current_path(m_previous, ignored);
        std::filesystem::remove_all(m_root, ignored);
    }

    working_directory(const working_directory &)            = delete;
    working_directory &operator=(const working_directory &) = delete;
    working_directory(working_directory &&)                 = delete;
    working_directory &operator=(working_directory &&)      = delete;

private:
    std::filesystem::path m_previous;
    std::filesystem::path m_root;
};

bool working_directory_converts()
{
    try
    {
        return !std::filesystem::current_path().generic_string().empty();
    }
    catch(const std::system_error &)
    {
        return false;
    }
}

}

TEST_CASE("a relative path in a working directory whose name cannot be converted is an unreadable file", "[chain]")
{
    const working_directory directory;
    std::ofstream("a.conf") << "x";
    const nucleus::load_result result = load("a.conf");
#if !defined(_WIN32)
    REQUIRE(working_directory_converts());
#endif
    CHECK(result.has_value() == working_directory_converts());
    if(result)
        return;
    CHECK(result.error().code == nucleus::errc::unreadable_source);
    CHECK(result.error().message == "the document path 'a.conf' leads to a file name that cannot be converted");
}

TEST_CASE("a path through links that lead to each other cannot be normalized", "[chain]")
{
    const working_directory directory;
    std::error_code         refused;
    std::filesystem::create_symlink("b.conf", "a.conf", refused);
    if(refused)
        SKIP("the system does not let this user create a link");
    std::filesystem::create_symlink("a.conf", "b.conf");
    const nucleus::load_result result = load("a.conf");
    REQUIRE_FALSE(result);
    CHECK(result.error().code == nucleus::errc::invalid_inheritance);
    CHECK(result.error().message == "inheritance chain: could not normalize path 'a.conf'");
}
