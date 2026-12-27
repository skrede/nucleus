#include "fuzz/xml_case.h"
#include "fuzz/xml_document_oracle.h"

#include "xml/persist_artifact.h"
#include "xml/persist_test_support.h"

#include "nucleus/expected.h"
#include "nucleus/config_space.h"

#include "nucleus/xml/xml_source.h"

#include "nucleus/config_source/source_stack.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <utility>
#include <optional>
#include <algorithm>
#include <filesystem>
#include <string_view>

#ifndef NUCLEUS_FUZZ_CORPUS_DIR
    #error "NUCLEUS_FUZZ_CORPUS_DIR must be defined by the build"
#endif

using nucleus::fuzz::case_of;
using nucleus::fuzz::loaded;
using nucleus::fuzz::outcome;
using nucleus::fuzz::xml_case;
using nucleus::xml_persist_test::temporary_artifact;

namespace {

struct corpus_input
{
    std::string  name;
    std::string  document;
    std::uint8_t options;
};

corpus_input read_input(const std::filesystem::path &file)
{
    std::ifstream in(file, std::ios::binary);
    REQUIRE(in);
    std::ostringstream buffer;
    buffer << in.rdbuf();
    const std::string input = buffer.str();
    REQUIRE_FALSE(input.empty());
    return corpus_input{file.filename().string(), input.substr(1), static_cast<std::uint8_t>(input.front())};
}

std::vector<corpus_input> corpus()
{
    const std::filesystem::path folder = std::filesystem::path(NUCLEUS_FUZZ_CORPUS_DIR) / "xml_document";
    CAPTURE(folder.string());
    REQUIRE(std::filesystem::is_directory(folder));
    std::vector<corpus_input> inputs;
    for(const std::filesystem::directory_entry &entry : std::filesystem::directory_iterator(folder))
        inputs.push_back(read_input(entry.path()));
    REQUIRE_FALSE(inputs.empty());
    std::ranges::sort(inputs, {}, &corpus_input::name);
    return inputs;
}

nucleus::load_result loaded_from_file(const corpus_input &input)
{
    const xml_case                                     at   = case_of(input.options);
    nucleus::expected<temporary_artifact, std::string> file = temporary_artifact::claim("document.xml");
    REQUIRE(file);
    nucleus::xml_persist_test::write_text(*file, input.document);
    nucleus::xml_source source = nucleus::xml_source::from(nucleus::xml_source_options::of_file(file->file().string()));
    if(at.named)
        source.with_space_name("site");
    nucleus::load_result result = load_config(space_of(at), nucleus::source_stack{std::move(source)}, options_of(at));
    nucleus::xml_persist_test::check_step(file->clean_up());
    return result;
}

}

TEST_CASE("every XML corpus file satisfies the XML oracle", "[fuzz]")
{
    for(const corpus_input &input : corpus())
    {
        CAPTURE(input.name);
        CHECK(nucleus::fuzz::xml_document_violation(input.document, input.options) == std::nullopt);
    }
}

TEST_CASE("every XML corpus file gives the same outcome from a string and from a file", "[fuzz]")
{
    for(const corpus_input &input : corpus())
    {
        CAPTURE(input.name);
        CHECK(outcome(loaded_from_file(input)) == outcome(loaded(input.document, case_of(input.options))));
    }
}

TEST_CASE("a place counts lines and characters, not bytes", "[fuzz]")
{
    const std::string places = "'cluster/host' is given twice, at line 2, column 17 and line 2, column 31";
    for(const corpus_input &input : corpus())
        if(input.name == "name_given_twice_behind_two_byte_letter")
        {
            CHECK(outcome(loaded(input.document, case_of(input.options))).ends_with(places));
            return;
        }
    FAIL("the corpus file is missing");
}
