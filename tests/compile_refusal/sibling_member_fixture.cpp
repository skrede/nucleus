// A registry that holds a reference to a sibling registry is refused: the reference makes it
// non-default-constructible, so it cannot satisfy flat_registry.

#include "nucleus/registry/flat_registry.h"

#include "nucleus/tokenizer/tokenizer_registry.h"

namespace {

class entangled_registry
{
public:
    explicit entangled_registry(nucleus::tokenizer_registry &sibling)
            : m_sibling(sibling)
    {
    }

private:
    nucleus::tokenizer_registry &m_sibling;
};

static_assert(nucleus::flat_registry<entangled_registry>,
              "a registry storing a sibling member violates flat ownership");

}

int main()
{
    return 0;
}
