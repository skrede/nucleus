function(nucleus_add_symptom_child name)
    list(TRANSFORM ARGN PREPEND "${nucleus_test_dir}/" OUTPUT_VARIABLE sources)
    add_executable(${name} ${sources})
    target_link_libraries(${name} PRIVATE nucleus::nucleus nucleus::runtime)
    target_include_directories(${name} PRIVATE ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../..)
    nucleus_enable_coverage(${name})
    nucleus_warnings(${name})
endfunction()

# Passes only while the child shows the named symptom. The fix deletes the entry.
function(nucleus_add_known_failing_process name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "CHILD;ARGUMENT;SYMPTOM;DEADLINE" "")
    add_test(
        NAME ${name}
        COMMAND ${CMAKE_COMMAND}
            -DNUCLEUS_CHILD=$<TARGET_FILE:${arg_CHILD}>
            -DNUCLEUS_ARGUMENT=${arg_ARGUMENT}
            -DNUCLEUS_SYMPTOM=${arg_SYMPTOM}
            -DNUCLEUS_DEADLINE=${arg_DEADLINE}
            -P ${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../../cmake/expect_symptom.cmake)
    math(EXPR limit "${arg_DEADLINE} + 60")
    set_tests_properties(${name} PROPERTIES TIMEOUT ${limit})
endfunction()

# The same child on an input small enough to finish, so a broken setup is red here. ctest ignores the exit code of a
# test that is judged by its output, so a sanitizer report has to be matched too.
function(nucleus_add_small_twin name child argument outcome)
    add_test(NAME ${name} COMMAND ${child} ${argument})
    set_tests_properties(${name} PROPERTIES TIMEOUT 60 PASS_REGULAR_EXPRESSION "finished: ${outcome}"
        FAIL_REGULAR_EXPRESSION "Sanitizer|runtime error:")
endfunction()

nucleus_add_symptom_child(fallback_scan_process fallback_scan.cpp)
nucleus_add_known_failing_process(fallback_scan_is_linear
    CHILD fallback_scan_process ARGUMENT 400000 SYMPTOM timeout DEADLINE 15)
nucleus_add_small_twin(fallback_scan_small_input fallback_scan_process 1000 "unresolved_token")

# Both inputs stay below the substitution budget, so only a limit on bytes can refuse them.
nucleus_add_symptom_child(reference_amplification_process
    reference_amplification.cpp capped_allocation.cpp ../replaced_allocation.cpp)
nucleus_add_known_failing_process(reference_amplification_is_refused
    CHILD reference_amplification_process ARGUMENT 9999 SYMPTOM ceiling DEADLINE 60)
nucleus_add_small_twin(reference_amplification_small_input reference_amplification_process 100 "loaded 10000000 bytes")

nucleus_add_symptom_child(tokenizer_amplification_process
    tokenizer_amplification.cpp capped_allocation.cpp ../replaced_allocation.cpp)
nucleus_add_known_failing_process(tokenizer_amplification_is_refused
    CHILD tokenizer_amplification_process ARGUMENT 12 SYMPTOM ceiling DEADLINE 60)
nucleus_add_small_twin(tokenizer_amplification_small_input tokenizer_amplification_process 3 "loaded 1500000 bytes")

nucleus_add_symptom_child(symptom_fixture symptom_fixture.cpp)
add_test(
    NAME expect_symptom_self_test
    COMMAND ${CMAKE_COMMAND}
        -DNUCLEUS_WRAPPER=${CMAKE_CURRENT_LIST_DIR}/../../cmake/expect_symptom.cmake
        -DNUCLEUS_FIXTURE=$<TARGET_FILE:symptom_fixture>
        -P ${CMAKE_CURRENT_LIST_DIR}/../../cmake/expect_symptom_self_test.cmake)
