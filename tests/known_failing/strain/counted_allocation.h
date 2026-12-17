#ifndef HPP_GUARD_NUCLEUS_TESTS_KNOWN_FAILING_STRAIN_COUNTED_ALLOCATION_H
#define HPP_GUARD_NUCLEUS_TESTS_KNOWN_FAILING_STRAIN_COUNTED_ALLOCATION_H

#include <cstdint>

namespace nucleus::known_failing {

// Calls of the global allocation functions since the process started.
uint64_t allocation_calls();

}

#endif
