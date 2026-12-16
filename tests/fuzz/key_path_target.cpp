#include "fuzz/field_input.h"
#include "fuzz/key_path_oracle.h"

#include <string>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string_view>

// libFuzzer declares its entry point in no header: https://llvm.org/docs/LibFuzzer.html#fuzz-target
extern "C" std::int32_t LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size);

extern "C" std::int32_t LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
    const std::string_view           input(reinterpret_cast<const char *>(data), size);
    const std::optional<std::string> violation = nucleus::fuzz::key_path_violation(nucleus::fuzz::split_fields(input).fields.front());
    if(violation)
    {
        std::cerr << "violation: " << *violation << std::endl;
        std::abort();
    }
    return 0;
}
