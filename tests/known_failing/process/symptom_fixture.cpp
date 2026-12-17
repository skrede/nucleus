#include "known_failing/process/stage.h"

#include <chrono>
#include <string>
#include <thread>
#include <cstdint>
#include <stdexcept>
#include <string_view>

namespace {

int32_t hang()
{
    std::this_thread::sleep_for(std::chrono::seconds(60));
    return 0;
}

int32_t run(std::string_view mode)
{
    namespace child = nucleus::known_failing;
    if(mode == "unreached")
        return child::ceiling_passed();
    child::reached(mode);
    if(mode == "finish")
        return child::finished("nothing went wrong");
    if(mode == "hang")
        return hang();
    if(mode == "hang_after_finish")
    {
        child::finished("but the process stays");
        return hang();
    }
    if(mode == "ceiling")
        return child::ceiling_passed();
    if(mode == "wrong_exit")
        return child::ceiling_passed() + 1;
    if(mode == "unexplained_exit")
        return 86;
    throw std::invalid_argument("unknown mode " + std::string(mode));
}

}

int main(int argc, char **argv)
{
    return run(argc == 2 ? argv[1] : "");
}
