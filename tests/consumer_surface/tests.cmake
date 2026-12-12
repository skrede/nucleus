function(nucleus_fixture_source out name deps)
    string(TOUPPER ${name} upper)
    set(source ${FETCHCONTENT_SOURCE_DIR_${upper}})
    if(NOT source AND EXISTS ${deps}/${name}-src)
        set(source ${deps}/${name}-src)
    endif()
    set(${out} ${source} PARENT_SCOPE)
endfunction()

function(nucleus_fixture_skip_reason out deps)
    if(NOT NUCLEUS_BUILD_SOURCE_XML)
        set(reason "the outer build has NUCLEUS_BUILD_SOURCE_XML OFF, so it populated no pugixml to hand on")
    elseif(pugixml_DIR)
        set(reason "the outer build resolved pugixml from the package at ${pugixml_DIR}, so it populated no source to hand on")
    else()
        set(reason "the outer build left no pugixml source under ${deps} to hand on")
    endif()
    set(${out} "${reason}" PARENT_SCOPE)
endfunction()

# The nested configures use the outer build's compiler and the dependency sources it populated,
# and run disconnected, because ctest must not need the network. A dependency not handed on
# therefore fails the configure rather than being cloned.
set(nucleus_fixture_deps ${CMAKE_BINARY_DIR}/_deps)
if(FETCHCONTENT_BASE_DIR)
    set(nucleus_fixture_deps ${FETCHCONTENT_BASE_DIR})
endif()
nucleus_fixture_source(nucleus_fixture_fmt fmt ${nucleus_fixture_deps})
set(nucleus_fixture_fmt_args)
if(nucleus_fixture_fmt)
    set(nucleus_fixture_fmt_args -DNUCLEUS_FIXTURE_FMT_SOURCE_DIR=${nucleus_fixture_fmt})
endif()

# Proves the top-level-derived NUCLEUS_WERROR default resolves OFF for a nested consumer whose own
# project() call precedes nucleus's. A bare "configure succeeds" check would be insufficient: the
# specific resolved cache value is the claim.
add_test(
    NAME nested_consumer_werror_default_off
    COMMAND ${CMAKE_COMMAND}
        -DNUCLEUS_FIXTURE_SOURCE_DIR=${CMAKE_SOURCE_DIR}/tests/consumer_surface/nested_consumer_fixture
        -DNUCLEUS_FIXTURE_BINARY_DIR=${CMAKE_BINARY_DIR}/nested_consumer_fixture_build
        -DNUCLEUS_FIXTURE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
        ${nucleus_fixture_fmt_args}
        -P ${CMAKE_SOURCE_DIR}/scripts/expect_nested_consumer_werror_off.cmake
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
)

# One process per case, because an option resolves once per process.
function(nucleus_werror_ceiling_case name expect id version top)
    add_test(
        NAME werror_ceiling_${name}
        COMMAND ${CMAKE_COMMAND} -DNUCLEUS_ROOT=${CMAKE_SOURCE_DIR} -DNUCLEUS_EXPECT_WERROR=${expect}
            -DCMAKE_CXX_COMPILER_ID=${id} -DCMAKE_CXX_COMPILER_VERSION=${version}
            -Dnucleus_IS_TOP_LEVEL=${top} ${ARGN}
            -P ${CMAKE_SOURCE_DIR}/scripts/expect_werror_ceiling.cmake)
endfunction()

set(nucleus_gnu ${NUCLEUS_VETTED_GNU})
set(nucleus_clang ${NUCLEUS_VETTED_Clang})
set(nucleus_apple ${NUCLEUS_VETTED_AppleClang})
math(EXPR nucleus_gnu_above "${nucleus_gnu} + 1")
math(EXPR nucleus_clang_above "${nucleus_clang} + 1")
math(EXPR nucleus_apple_above "${nucleus_apple} + 1")
nucleus_werror_ceiling_case(gnu_above_off OFF GNU ${nucleus_gnu_above}.0.0 ON)
nucleus_werror_ceiling_case(clang_above_off OFF Clang ${nucleus_clang_above}.0.0 ON)
nucleus_werror_ceiling_case(appleclang_above_off OFF AppleClang
    ${nucleus_apple_above}.0.0.${nucleus_apple_above}000000 ON)
nucleus_werror_ceiling_case(gnu_at_vetted_on ON GNU ${nucleus_gnu}.2.0 ON)
nucleus_werror_ceiling_case(clang_at_vetted_on ON Clang ${nucleus_clang}.1.4 ON)
nucleus_werror_ceiling_case(appleclang_at_vetted_on ON AppleClang ${nucleus_apple}.0.0.${nucleus_apple}000101 ON)
nucleus_werror_ceiling_case(explicit_on_wins ON GNU ${nucleus_gnu_above}.0.0 ON -DNUCLEUS_WERROR=ON)
nucleus_werror_ceiling_case(explicit_off_wins OFF GNU ${nucleus_gnu}.2.0 ON -DNUCLEUS_WERROR=OFF)
nucleus_werror_ceiling_case(nested_above_off OFF GNU ${nucleus_gnu_above}.0.0 OFF)
nucleus_werror_ceiling_case(nested_explicit_on ON GNU ${nucleus_gnu_above}.0.0 OFF -DNUCLEUS_WERROR=ON)
nucleus_werror_ceiling_case(unvetted_id_default ON MSVC 19.44.35207 ON)

# Proves a vendoring consumer that installs an executable of its own is not forced to keep a
# transitive dependency's install rules enabled. Linux-only: the claim is about CMake option
# resolution, and the entry costs a second nucleus configure plus a dependency population no other
# platform's suite run should pay for. Here too the specific resolved cache value is the claim.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # With no pugixml population to hand on, the gate is skipped and names why.
    nucleus_fixture_source(nucleus_fixture_pugixml pugixml ${nucleus_fixture_deps})
    if(nucleus_fixture_pugixml)
        set(nucleus_fixture_args -DNUCLEUS_FIXTURE_PUGIXML_SOURCE_DIR=${nucleus_fixture_pugixml})
    else()
        nucleus_fixture_skip_reason(nucleus_fixture_reason ${nucleus_fixture_deps})
        set(nucleus_fixture_args "-DNUCLEUS_FIXTURE_SKIP_REASON=${nucleus_fixture_reason}")
    endif()
    add_test(
        NAME nested_consumer_install_default_off
        COMMAND ${CMAKE_COMMAND}
            -DNUCLEUS_FIXTURE_SOURCE_DIR=${CMAKE_SOURCE_DIR}/tests/consumer_surface/install_consumer_fixture
            -DNUCLEUS_FIXTURE_BINARY_DIR=${CMAKE_BINARY_DIR}/install_consumer_fixture_build
            -DNUCLEUS_FIXTURE_PREFIX_DIR=${CMAKE_BINARY_DIR}/install_consumer_fixture_prefix
            -DNUCLEUS_FIXTURE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
            ${nucleus_fixture_args}
            ${nucleus_fixture_fmt_args}
            -P ${CMAKE_SOURCE_DIR}/scripts/expect_install_off.cmake
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    )
    # A nested configure, a dependency population and a consumer build are not a unit test's
    # budget, and a per-test TIMEOUT outranks ctest --timeout.
    set_tests_properties(nested_consumer_install_default_off PROPERTIES TIMEOUT 1200
        SKIP_RETURN_CODE 77 SKIP_REGULAR_EXPRESSION "install gate check skipped: ")
endif()
