#ifndef HPP_GUARD_NUCLEUS_TESTS_FUZZ_CORPUS_FOLDER_H
#define HPP_GUARD_NUCLEUS_TESTS_FUZZ_CORPUS_FOLDER_H

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <filesystem>

#ifndef NUCLEUS_FUZZ_CORPUS_DIR
    #error "NUCLEUS_FUZZ_CORPUS_DIR must be defined by the build"
#endif

namespace nucleus::fuzz {

inline std::vector<std::filesystem::path> corpus_files(const std::string &target)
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

inline std::string corpus_input(const std::filesystem::path &file)
{
    std::ifstream in(file, std::ios::binary);
    REQUIRE(in);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

}

#endif
