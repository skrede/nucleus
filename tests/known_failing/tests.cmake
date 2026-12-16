add_test(
    NAME known_failing_markers
    COMMAND ${CMAKE_COMMAND}
        -DNUCLEUS_TESTS_DIR=${CMAKE_CURRENT_LIST_DIR}/..
        -DNUCLEUS_KNOWN_FAILING=report
        -P ${CMAKE_CURRENT_LIST_DIR}/../cmake/check_known_failing.cmake)

add_test(
    NAME known_failing_markers_self_test
    COMMAND ${CMAKE_COMMAND}
        -DNUCLEUS_SCAN=${CMAKE_CURRENT_LIST_DIR}/../cmake/check_known_failing.cmake
        -DNUCLEUS_WORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/known_failing_seeds
        -P ${CMAKE_CURRENT_LIST_DIR}/../cmake/check_known_failing_self_test.cmake)
