#include "known_failing/replaced_allocation.h"

#include <cstddef>
#include <cstdlib>

namespace {

// A string that doubles as it grows asks for more than the byte ceiling of a load before it holds as much.
constexpr std::size_t largest_request = std::size_t{256} * 1024 * 1024;

}

void *nucleus::known_failing::allocate(std::size_t size)
{
    return size > largest_request ? nullptr : std::malloc(size == 0 ? 1 : size);
}
