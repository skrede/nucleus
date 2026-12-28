nucleus_add_test(key_path_oracle_test)
nucleus_add_test(corpus_replay_test
    DEFINES NUCLEUS_FUZZ_CORPUS_DIR="${CMAKE_CURRENT_LIST_DIR}/corpus")
nucleus_add_test(token_oracle_test LINK nucleus::runtime)
nucleus_add_test(token_corpus_replay_test
    LINK nucleus::runtime
    DEFINES NUCLEUS_FUZZ_CORPUS_DIR="${CMAKE_CURRENT_LIST_DIR}/corpus")

if(NUCLEUS_BUILD_FUZZERS)
    nucleus_add_fuzz_target(key_path_fuzz ${nucleus_test_dir}/key_path_target.cpp)
    nucleus_add_fuzz_target(token_fuzz ${nucleus_test_dir}/token_target.cpp nucleus::runtime)
endif()

if(NUCLEUS_BUILD_SOURCE_XML)
    nucleus_add_test(xml_document_oracle_test
        SOURCES xml_document_oracle_test.cpp xml_scan_test.cpp malformed_scan_test.cpp narrow_text_test.cpp
        LINK nucleus::xml)
    nucleus_add_test(xml_corpus_replay_test
        LINK nucleus::xml
        DEFINES NUCLEUS_FUZZ_CORPUS_DIR="${CMAKE_CURRENT_LIST_DIR}/corpus")
    if(NUCLEUS_BUILD_FUZZERS)
        nucleus_add_fuzz_target(xml_document_fuzz ${nucleus_test_dir}/xml_document_target.cpp nucleus::xml)
    endif()
endif()

function(nucleus_fuzzing_refusal_case name compiler_id system sanitizer tests expected)
    add_test(
        NAME fuzzing_refusal_${name}
        COMMAND ${CMAKE_COMMAND} -DNUCLEUS_ROOT=${CMAKE_SOURCE_DIR}
            -DNUCLEUS_COMPILER_ID=${compiler_id} -DNUCLEUS_SYSTEM=${system} -DNUCLEUS_SANITIZED=${sanitizer}
            -DNUCLEUS_TESTED=${tests}
            "-DNUCLEUS_EXPECTED_REFUSAL=${expected}"
            -P ${CMAKE_SOURCE_DIR}/scripts/expect_fuzzing_refusal.cmake)
endfunction()

nucleus_fuzzing_refusal_case(clang_on_linux_accepted Clang Linux OFF ON none)
nucleus_fuzzing_refusal_case(appleclang AppleClang Darwin OFF ON "the compiler is AppleClang")
nucleus_fuzzing_refusal_case(gnu GNU Linux OFF ON "the compiler is GNU")
nucleus_fuzzing_refusal_case(msvc MSVC Windows OFF ON "the compiler is MSVC")
nucleus_fuzzing_refusal_case(clang_on_windows Clang Windows OFF ON "the system is Windows")
nucleus_fuzzing_refusal_case(sanitizer Clang Linux ON ON "NUCLEUS_BUILD_SANITIZER cannot be combined with it")
nucleus_fuzzing_refusal_case(without_tests Clang Linux OFF OFF "NUCLEUS_BUILD_TESTS must be on")
