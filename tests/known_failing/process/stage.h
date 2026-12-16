#ifndef HPP_GUARD_NUCLEUS_TESTS_KNOWN_FAILING_PROCESS_STAGE_H
#define HPP_GUARD_NUCLEUS_TESTS_KNOWN_FAILING_PROCESS_STAGE_H

#include "nucleus/error.h"
#include "nucleus/config.h"
#include "nucleus/config_space.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/config_source/source_stack.h"

#include <new>
#include <string>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace nucleus::known_failing {

// expect_symptom.cmake reads these lines and exit codes. Each line is flushed, because a deadline kills the process.
inline void reached(std::string_view stage)
{
    std::cout << "reached: " << stage << std::endl;
}

inline int32_t finished(std::string_view outcome)
{
    std::cout << "finished: " << outcome << std::endl;
    return 0;
}

inline int32_t ceiling_passed()
{
    std::cout << "symptom: allocation ceiling passed" << std::endl;
    return 86;
}

inline std::size_t size_argument(int argc, char **argv)
{
    if(argc != 2)
        throw std::invalid_argument("one argument is required, the size of the input");
    return std::stoul(argv[1]);
}

// The value under test is the one at server/host.
inline int32_t load_through(std::string_view stage, config_space_builder builder, runtime_source source)
{
    const config_space space = std::move(builder).build().value();
    source_stack       stack{std::move(source)};
    reached(stage);
    try
    {
        const load_result loaded = load_config(space, stack);
        if(!loaded)
            return finished(to_string(loaded.error().code));
        return finished("loaded " + std::to_string(loaded->get("server/host").value_or("").size()) + " bytes");
    }
    catch(const std::bad_alloc &)
    {
        return ceiling_passed();
    }
}

}

#endif
