// A default-constructible registry that can also be constructed from a sibling registry is refused:
// that constructor would let it capture the sibling.

#include "nucleus/registry/flat_registry.h"

#include "nucleus/schema/schema_registry.h"

#include "nucleus/tokenizer/tokenizer_registry.h"

namespace {

class entangling_registry
{
public:
    entangling_registry() = default;
    explicit entangling_registry(nucleus::tokenizer_registry *) {}
};

static_assert(nucleus::flat_registry<entangling_registry>,
              "default-constructible, so the plain concept passes it");

// The concept rather than independently_constructible, whose own constraint would fail first and hide
// the message.
static_assert(nucleus::independent_of<
                      entangling_registry,
                      nucleus::tokenizer_registry,
                      nucleus::schema_registry>,
              "a registry constructible from a sibling violates flat ownership");

}

int main()
{
    return 0;
}
