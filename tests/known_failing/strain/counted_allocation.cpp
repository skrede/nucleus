#include "known_failing/strain/counted_allocation.h"

#include "known_failing/replaced_allocation.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>

namespace {

constinit std::atomic<uint64_t> calls{0};

}

void *nucleus::known_failing::allocate(std::size_t size)
{
    calls.fetch_add(1, std::memory_order_relaxed);
    return std::malloc(size == 0 ? 1 : size);
}

uint64_t nucleus::known_failing::allocation_calls()
{
    return calls.load(std::memory_order_relaxed);
}
