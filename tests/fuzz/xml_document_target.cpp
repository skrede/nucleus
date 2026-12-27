#include "fuzz/xml_document_oracle.h"

#include <string>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string_view>

// libFuzzer declares its entry point in no header: https://llvm.org/docs/LibFuzzer.html#fuzz-target
extern "C" std::int32_t LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size);

// The first byte holds the options. The rest is the document whole, since one in UTF-16 is full of NUL bytes.
extern "C" std::int32_t LLVMFuzzerTestOneInput(const std::uint8_t *data, std::size_t size)
{
    if(size == 0)
        return 0;
    const std::string_view           input(reinterpret_cast<const char *>(data), size);
    const std::optional<std::string> violation = nucleus::fuzz::xml_document_violation(input.substr(1), data[0]);
    if(violation)
    {
        std::cerr << "violation: " << *violation << std::endl;
        std::abort();
    }
    return 0;
}
