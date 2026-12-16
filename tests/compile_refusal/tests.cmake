# Each refusal runs through a wrapper that requires the build to fail with the fixture's own diagnostic, so
# an unrelated compile break cannot pass for a refusal. RUN_SERIAL because each test builds in this tree.
set(nucleus_refusal_wrapper ${CMAKE_SOURCE_DIR}/scripts/expect_warning_compile_failure.cmake)

function(nucleus_add_refusal_fixture fixture)
    add_executable(${fixture} EXCLUDE_FROM_ALL ${nucleus_test_dir}/${fixture}.cpp)
    target_link_libraries(${fixture} PRIVATE nucleus::nucleus)
    target_include_directories(${fixture} PRIVATE ${CMAKE_SOURCE_DIR}/lib/core/src)
endfunction()

function(nucleus_add_compile_refusal name fixture diagnostic)
    nucleus_add_refusal_fixture(${fixture})
    add_test(
        NAME ${name}
        COMMAND ${CMAKE_COMMAND}
            -DNUCLEUS_BUILD_DIR=${CMAKE_BINARY_DIR}
            -DNUCLEUS_TARGET=${fixture}
            -DNUCLEUS_CONFIG=$<CONFIG>
            -DNUCLEUS_EXPECT=${diagnostic}
            -P ${nucleus_refusal_wrapper}
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    set_tests_properties(${name} PROPERTIES RUN_SERIAL TRUE)
endfunction()

function(nucleus_add_refusal_wrapper_self_test name fixture reason)
    nucleus_add_refusal_fixture(${fixture})
    add_test(
        NAME ${name}
        COMMAND ${CMAKE_COMMAND}
            -DNUCLEUS_WRAPPER=${nucleus_refusal_wrapper}
            -DNUCLEUS_BUILD_DIR=${CMAKE_BINARY_DIR}
            -DNUCLEUS_TARGET=${fixture}
            -DNUCLEUS_CONFIG=$<CONFIG>
            -DNUCLEUS_REASON=${reason}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/${nucleus_test_dir}/self_test.cmake
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
    set_tests_properties(${name} PROPERTIES RUN_SERIAL TRUE)
endfunction()

nucleus_add_compile_refusal(flat_ownership_negative_compile sibling_member_fixture
    "a registry storing a sibling member violates flat ownership")
nucleus_add_compile_refusal(flat_ownership_entangling_ctor_negative_compile entangling_ctor_fixture
    "a registry constructible from a sibling violates flat ownership")
nucleus_add_compile_refusal(source_concept_unsatisfied_compile source_concept_unsatisfied_fixture
    "a struct missing pull() must not satisfy config_source")

# nucleus_warnings() puts this fixture under the same -Werror a developer hits locally. GCC has no such
# diagnostic, and without -Werror the fixture only warns.
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND NUCLEUS_WERROR)
    nucleus_add_compile_refusal(reintroduced_warning_negative_compile reintroduced_warning_fixture
        unused-private-field)
    nucleus_warnings(reintroduced_warning_fixture)
endif()

nucleus_add_refusal_wrapper_self_test(refusal_wrapper_rejects_clean_compile compiles_fixture
    "compiled cleanly")
nucleus_add_refusal_wrapper_self_test(refusal_wrapper_rejects_unrelated_break unrelated_break_fixture
    "the build broke for a different reason")
