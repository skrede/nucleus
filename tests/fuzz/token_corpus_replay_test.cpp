#include "fuzz/token_oracle.h"
#include "fuzz/corpus_folder.h"

#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <filesystem>

TEST_CASE("every token corpus file satisfies the token oracle", "[fuzz]")
{
    for(const std::filesystem::path &file : nucleus::fuzz::corpus_files("token"))
    {
        CAPTURE(file.filename().string());
        CHECK(nucleus::fuzz::token_violation(nucleus::fuzz::corpus_input(file)) == std::nullopt);
    }
}
