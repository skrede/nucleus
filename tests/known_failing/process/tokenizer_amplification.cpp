#include "known_failing/process/stage.h"

#include "nucleus/config_space.h"

#include "nucleus/runtime/runtime_source.h"

#include "nucleus/tokenizer/tokenizer.h"
#include "nucleus/tokenizer/tokenizer_builder.h"

#include <string>
#include <cstddef>
#include <utility>
#include <stdexcept>
#include <string_view>

namespace {

nucleus::tokenizer doubling_tokenizer(std::size_t depth)
{
    nucleus::tokenizer_builder builder("route");
    builder.set_wildcard([depth](std::string_view name) -> nucleus::token_result
                         {
        const std::size_t level = std::stoul(std::string(name));
        std::string       text(100'000, 'x');
        if(level == depth)
            return text;
        const std::string child = "${route." + std::to_string(level + 1) + "}";
        return text + child + child; });
    return std::move(builder).build();
}

}

int main(int argc, char **argv)
{
    nucleus::config_space_builder builder;
    if(!builder.install_tokenizer(doubling_tokenizer(nucleus::known_failing::size_argument(argc, argv))))
        throw std::logic_error("the doubling tokenizer was refused");

    nucleus::runtime_source source;
    source.set("server/host", "${route.0}");
    return nucleus::known_failing::load_through("tokenizer expansion", std::move(builder), std::move(source));
}
