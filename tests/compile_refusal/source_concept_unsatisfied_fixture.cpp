// A source without pull() is refused: it does not satisfy config_source, so it cannot be placed in a
// source_stack.

#include "nucleus/capability.h"

#include "nucleus/config_source/source_stack.h"
#include "nucleus/config_source/source_concept.h"

namespace {

struct missing_pull
{
    nucleus::capability_descriptor capabilities() const { return {}; }
};

static_assert(nucleus::config_source<missing_pull>,
              "a struct missing pull() must not satisfy config_source");

}

int main()
{
    // The constrained variadic ctor must also reject missing_pull.
    nucleus::source_stack stack{missing_pull{}};
    return 0;
}
