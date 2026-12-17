option(NUCLEUS_BUILD_FUZZERS "Build the libFuzzer targets and instrument the whole tree (upstream Clang on Linux)" OFF)

# Takes every input as an argument, so a script can check the refusals for compilers the host does not have.
function(nucleus_fuzzing_refusal out compiler_id system sanitizer tests)
    set(reason "")
    if(NOT compiler_id STREQUAL "Clang")
        set(reason "the targets need upstream Clang and its libFuzzer runtime, and the compiler is ${compiler_id}")
    elseif(NOT system STREQUAL "Linux")
        set(reason "the targets are supported on Linux only, and the system is ${system}")
    elseif(sanitizer)
        set(reason "the option already turns on AddressSanitizer and UBSan, so NUCLEUS_BUILD_SANITIZER cannot be combined with it")
    elseif(NOT tests)
        set(reason "the targets are registered with the tests, so NUCLEUS_BUILD_TESTS must be on")
    endif()
    if(reason)
        set(reason "NUCLEUS_BUILD_FUZZERS is refused: ${reason}")
    endif()
    set(${out} "${reason}" PARENT_SCOPE)
endfunction()

# Extra arguments are libraries to link besides the core.
function(nucleus_add_fuzz_target name source)
    add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE nucleus::nucleus ${ARGN})
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_options(${name} PRIVATE -fsanitize=fuzzer)
    nucleus_warnings(${name})
endfunction()

if(NUCLEUS_BUILD_FUZZERS)
    nucleus_fuzzing_refusal(nucleus_fuzzing_reason
        "${CMAKE_CXX_COMPILER_ID}" "${CMAKE_SYSTEM_NAME}" "${NUCLEUS_BUILD_SANITIZER}" "${NUCLEUS_BUILD_TESTS}")
    if(nucleus_fuzzing_reason)
        message(FATAL_ERROR "${nucleus_fuzzing_reason}")
    endif()
    add_compile_options(-fsanitize=fuzzer-no-link,address,undefined -fno-sanitize-recover=undefined
                        -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
endif()
