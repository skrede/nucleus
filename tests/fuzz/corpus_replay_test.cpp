#include "fuzz/field_input.h"
#include "fuzz/key_path_oracle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <optional>
#include <algorithm>
#include <filesystem>

#ifndef NUCLEUS_FUZZ_CORPUS_DIR
    #error "NUCLEUS_FUZZ_CORPUS_DIR must be defined by the build"
#endif

namespace {

std::vector<std::filesystem::path> corpus_files(const std::string &target)
{
    const std::filesystem::path folder = std::filesystem::path(NUCLEUS_FUZZ_CORPUS_DIR) / target;
    CAPTURE(folder.string());
    REQUIRE(std::filesystem::is_directory(folder));
    std::vector<std::filesystem::path> files;
    for(const std::filesystem::directory_entry &entry : std::filesystem::directory_iterator(folder))
        files.push_back(entry.path());
    REQUIRE_FALSE(files.empty());
    std::sort(files.begin(), files.end());
    return files;
}

std::string read_input(const std::filesystem::path &file)
{
    std::ifstream in(file, std::ios::binary);
    REQUIRE(in);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

}

TEST_CASE("every key path corpus file satisfies the key path oracle", "[fuzz]")
{
    for(const std::filesystem::path &file : corpus_files("key_path"))
    {
        CAPTURE(file.filename().string());
        const std::string input = read_input(file);
        CHECK(nucleus::fuzz::key_path_violation(nucleus::fuzz::split_fields(input).fields.front()) == std::nullopt);
    }
}
