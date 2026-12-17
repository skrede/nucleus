# Runs the marker scan on seeded trees and checks its verdict and its message.
#
# Usage: cmake -DNUCLEUS_SCAN=<check_known_failing.cmake> -DNUCLEUS_WORK_DIR=<scratch directory>
#              -P tests/cmake/check_known_failing_self_test.cmake

cmake_minimum_required(VERSION 3.25)

foreach(required NUCLEUS_SCAN NUCLEUS_WORK_DIR)
    if("${${required}}" STREQUAL "")
        message(FATAL_ERROR "${required} must be defined and non-empty")
    endif()
endforeach()
file(REMOVE_RECURSE "${NUCLEUS_WORK_DIR}")

function(seed tree file text)
    file(WRITE "${NUCLEUS_WORK_DIR}/${tree}/${file}" "${text}")
endfunction()

function(seed_control tree)
    seed(${tree} completion/emitter_model_test.cpp
        [[TEST_CASE("a drive whose bash exits non-zero fails whatever it printed", "[smoke][!shouldfail]")
{
}
]])
endfunction()

function(seed_test tree text)
    seed_control(${tree})
    seed(${tree} area/seeded_test.cpp "${text}\n{\n}\n")
endfunction()

function(expect verdict tree mode reason)
    execute_process(
        COMMAND "${CMAKE_COMMAND}"
            "-DNUCLEUS_TESTS_DIR=${NUCLEUS_WORK_DIR}/${tree}"
            "-DNUCLEUS_KNOWN_FAILING=${mode}"
            -P "${NUCLEUS_SCAN}"
        RESULT_VARIABLE result
        OUTPUT_VARIABLE output
        ERROR_VARIABLE  error)
    set(seen refused)
    if(result EQUAL 0)
        set(seen accepted)
    endif()
    # message(FATAL_ERROR) wraps its text, so a reason can be split across lines.
    string(REGEX REPLACE "[ \t\r\n]+" " " collapsed "${output}${error}")
    string(FIND "${collapsed}" "${reason}" position)
    if(NOT seen STREQUAL verdict OR position EQUAL -1)
        message(FATAL_ERROR "in ${mode} mode the '${tree}' tree was ${seen}, but it must be ${verdict} "
                            "with '${reason}'. The scan printed:\n${output}${error}")
    endif()
endfunction()

function(expect_marker tree listing counts)
    expect(accepted ${tree} report "${listing}")
    expect(accepted ${tree} report "known-failing markers: 1 (${counts})")
    expect(refused ${tree} refuse "1 known-failing markers remain")
endfunction()

seed_control(clean)
expect(accepted clean refuse "known-failing markers: 0 (test 0, rule 0, process 0)")

seed_test(pinned_test [[TEST_CASE("node[0] is kept; so is node[1]", "[known_failing][area][!shouldfail]")]])
expect_marker(pinned_test
    [[test area/seeded_test.cpp "node[0] is kept; so is node[1]"]] "test 1, rule 0, process 0")

seed_test(tag_on_second_line "TEST_CASE(\"a host is kept\",\n          \"[known_failing][!shouldfail]\")")
expect_marker(tag_on_second_line
    [[test area/seeded_test.cpp "a host is kept"]] "test 1, rule 0, process 0")

seed_control(matrix_rule)
seed(matrix_rule area/cells.h "inline bool known_failing_lost_host(const cell &at)\n{\n    return false;\n}\n")
expect_marker(matrix_rule
    [[rule area/cells.h "known_failing_lost_host"]] "test 0, rule 1, process 0")

seed_control(rule_in_source)
seed(rule_in_source area/cells_test.cpp "bool known_failing_lost_host(const cell &at)\n{\n    return false;\n}\n")
expect_marker(rule_in_source
    [[rule area/cells_test.cpp "known_failing_lost_host"]] "test 0, rule 1, process 0")

seed_control(test_in_header)
seed(test_in_header area/shared_cases.h "TEST_CASE(\"a host is kept\", \"[known_failing][!shouldfail]\")\n{\n}\n")
expect_marker(test_in_header
    [[test area/shared_cases.h "a host is kept"]] "test 1, rule 0, process 0")

seed_control(untagged_in_header)
seed(untagged_in_header area/shared_cases.h "TEST_CASE(\"a port is kept\", \"[!shouldfail]\")\n{\n}\n")
expect(refused untagged_in_header report "!mayfail without the known-failing tag on 'a port is kept'")

seed_control(own_process)
seed(own_process area/tests.cmake "nucleus_add_known_failing_process(slow_host\n    SYMPTOM timeout)\n")
expect_marker(own_process
    [[process area/tests.cmake "slow_host"]] "test 0, rule 0, process 1")

seed_test(untagged_shouldfail [[TEST_CASE("a port is kept", "[area][!shouldfail]")]])
expect(refused untagged_shouldfail report "!mayfail without the known-failing tag on 'a port is kept'")

seed_test(untagged_mayfail [[TEST_CASE("a port is kept", "[area][!mayfail]")]])
expect(refused untagged_mayfail report "!mayfail without the known-failing tag on 'a port is kept'")

seed_test(tag_alone [[TEST_CASE("a port is kept", "[known_failing][area]")]])
expect(refused tag_alone report "the known-failing tag without !shouldfail on 'a port is kept'")

seed_test(brace_in_name [[TEST_CASE("a ${port} is kept", "[known_failing][!shouldfail]")]])
expect(refused brace_in_name report "2 tags are written but 0 belong to a readable test case")

seed(no_control area/seeded_test.cpp "TEST_CASE(\"a port is kept\", \"[area]\")\n{\n}\n")
expect(refused no_control report "the permanent control")

seed(no_test_source area/tests.cmake "nucleus_add_test(host_test)\n")
expect(refused no_test_source report "no test source found under")

expect(refused clean count "must be report or refuse, not 'count'")
