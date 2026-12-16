#include "known_failing/process/stage.h"

#include "nucleus/config_space.h"

#include "nucleus/runtime/runtime_source.h"

#include <string>
#include <cstddef>
#include <utility>

int main(int argc, char **argv)
{
    std::string references;
    for(std::size_t left = nucleus::known_failing::size_argument(argc, argv); left != 0; --left)
        references += "${abs:server/name}";

    nucleus::runtime_source source;
    source.set("server/name", std::string(100'000, 'x')).set("server/host", std::move(references));
    return nucleus::known_failing::load_through("reference expansion", nucleus::config_space_builder{}, std::move(source));
}
