#include "nucleus/config_source/config_source.h"
#include "nucleus/config_source/source_handle.h"
#include "nucleus/config_source/inherit_declaration.h"

#include "nucleus/schema/projection.h"

#include "nucleus/error.h"
#include "nucleus/capability.h"

#include <catch2/catch_test_macros.hpp>

#include <utility>

namespace {

struct flat_source
{
    static nucleus::capability_descriptor capabilities() { return {nucleus::capability::nesting}; }

    static nucleus::config_source_result pull() { return nucleus::config_source_batch{}; }
};

bool asserts_enabled()
{
#ifdef NDEBUG
    return false;
#else
    return true;
#endif
}

void skip_unless_release()
{
    if(asserts_enabled())
        SKIP("debug builds assert on a moved-from source_handle; the refusal is the release-build contract");
}

}

TEST_CASE("source_handle: a moved-from handle refuses to pull in release builds", "[source_handle]")
{
    skip_unless_release();
    nucleus::source_handle       handle{flat_source{}};
    const nucleus::source_handle taken{std::move(handle)};

    const nucleus::config_source_result pulled = handle.pull(); // NOLINT(bugprone-use-after-move)
    REQUIRE_FALSE(pulled);
    CHECK(pulled.error().code == nucleus::errc::unreadable_source);
    CHECK(pulled.error().message == "pull() on a moved-from source_handle");
}

TEST_CASE("source_handle: a moved-from handle reports no capabilities and no inheritance", "[source_handle]")
{
    skip_unless_release();
    nucleus::source_handle       handle{flat_source{}};
    const nucleus::source_handle taken{std::move(handle)};

    // NOLINTBEGIN(bugprone-use-after-move): the moved-from handle is the object under test
    const nucleus::capability_descriptor caps = handle.capabilities();
    for(const nucleus::capability cap : {nucleus::capability::nesting, nucleus::capability::duplicate_keys,
                                         nucleus::capability::typed_scalars, nucleus::capability::comments,
                                         nucleus::capability::ordering})
        CHECK_FALSE(caps.supports(cap));

    const nucleus::inherit_declaration flat     = taken.inheritance();
    const nucleus::inherit_declaration declared = handle.inheritance();
    // NOLINTEND(bugprone-use-after-move)
    CHECK(declared.which == flat.which);
    CHECK(declared.path == flat.path);
}

TEST_CASE("source_handle: a projection on a moved-from handle does nothing", "[source_handle]")
{
    skip_unless_release();
    nucleus::source_handle       handle{flat_source{}};
    const nucleus::source_handle taken{std::move(handle)};
    nucleus::schema_projection   projection;
    projection.set_repeated_container("servers");

    handle.apply_projection(projection); // NOLINT(bugprone-use-after-move)
    CHECK_FALSE(handle.valid());
    CHECK(taken.valid());
}
