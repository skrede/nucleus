#include "fuzz/field_input.h"
#include "fuzz/corpus_folder.h"
#include "fuzz/key_path_oracle.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <optional>
#include <filesystem>

TEST_CASE("every key path corpus file satisfies the key path oracle", "[fuzz]")
{
    for(const std::filesystem::path &file : nucleus::fuzz::corpus_files("key_path"))
    {
        CAPTURE(file.filename().string());
        const std::string input = nucleus::fuzz::corpus_input(file);
        CHECK(nucleus::fuzz::key_path_violation(nucleus::fuzz::split_fields(input).fields.front()) == std::nullopt);
    }
}
