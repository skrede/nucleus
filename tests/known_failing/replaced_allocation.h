#ifndef HPP_GUARD_NUCLEUS_TESTS_KNOWN_FAILING_REPLACED_ALLOCATION_H
#define HPP_GUARD_NUCLEUS_TESTS_KNOWN_FAILING_REPLACED_ALLOCATION_H

#include <cstddef>

namespace nucleus::known_failing {

// Every executable that links replaced_allocation.cpp defines this one. It returns a block that std::free releases, or
// null to refuse the request, and never throws.
void *allocate(std::size_t size);

}

#endif
