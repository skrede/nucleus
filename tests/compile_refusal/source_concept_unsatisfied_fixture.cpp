// A source without pull() is refused: it does not satisfy config_source.

#include "nucleus/capability.h"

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
    return 0;
}
