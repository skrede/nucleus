#include "known_failing/strain/counted_allocation.h"

#include <new>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>

namespace {

constinit std::atomic<uint64_t> calls{0};

void *allocate(std::size_t size)
{
    calls.fetch_add(1, std::memory_order_relaxed);
    return std::malloc(size == 0 ? 1 : size);
}

void *allocate_or_throw(std::size_t size)
{
    if(void *block = allocate(size))
        return block;
    throw std::bad_alloc();
}

}

uint64_t nucleus::known_failing::allocation_calls()
{
    return calls.load(std::memory_order_relaxed);
}

// Apple's clang leaves sized deallocation off, and the standard headers then declare neither sized form.
void operator delete(void *block, std::size_t size) noexcept;
void operator delete[](void *block, std::size_t size) noexcept;

// A sanitizer pairs every form with its own delete, so a form left out is reported as a mismatch. No type here is
// over-aligned, so the aligned forms stay with the toolchain.
void *operator new(std::size_t size) { return allocate_or_throw(size); }
void *operator new[](std::size_t size) { return allocate_or_throw(size); }
void *operator new(std::size_t size, const std::nothrow_t &) noexcept { return allocate(size); }
void *operator new[](std::size_t size, const std::nothrow_t &) noexcept { return allocate(size); }

void operator delete(void *block) noexcept { std::free(block); }
void operator delete[](void *block) noexcept { std::free(block); }
void operator delete(void *block, std::size_t) noexcept { std::free(block); }
void operator delete[](void *block, std::size_t) noexcept { std::free(block); }
void operator delete(void *block, const std::nothrow_t &) noexcept { std::free(block); }
void operator delete[](void *block, const std::nothrow_t &) noexcept { std::free(block); }
