#include "known_failing/process/stage.h"

#include "nucleus/config_space.h"

#include "nucleus/runtime/runtime_source.h"

#include <string>
#include <cstddef>
#include <utility>

int main(int argc, char **argv)
{
    std::string value = "${string.upper";
    for(std::size_t left = nucleus::known_failing::size_argument(argc, argv); left != 0; --left)
        value += "()";
    value += "}";

    nucleus::runtime_source source;
    source.set("server/host", std::move(value));
    return nucleus::known_failing::load_through("fallback operator scan", nucleus::config_space_builder{}, std::move(source));
}
