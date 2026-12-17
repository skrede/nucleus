# Runs expect_symptom.cmake over a fixture that shows each symptom on demand and checks its verdict and its message.
#
# Usage: cmake -DNUCLEUS_WRAPPER=<expect_symptom.cmake> -DNUCLEUS_FIXTURE=<symptom_fixture executable>
#              -P tests/cmake/expect_symptom_self_test.cmake

cmake_minimum_required(VERSION 3.25)

foreach(required NUCLEUS_WRAPPER NUCLEUS_FIXTURE)
    if("${${required}}" STREQUAL "")
        message(FATAL_ERROR "${required} must be defined and non-empty")
    endif()
endforeach()

function(expect verdict mode symptom deadline reason)
    execute_process(
        COMMAND "${CMAKE_COMMAND}"
            "-DNUCLEUS_CHILD=${NUCLEUS_FIXTURE}"
            "-DNUCLEUS_ARGUMENT=${mode}"
            "-DNUCLEUS_SYMPTOM=${symptom}"
            "-DNUCLEUS_DEADLINE=${deadline}"
            -P "${NUCLEUS_WRAPPER}"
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
        message(FATAL_ERROR "'${mode}' was ${seen} as ${symptom}, but it must be ${verdict} with '${reason}'. "
                            "The wrapper printed:\n${output}${error}")
    endif()
endfunction()

# Has to outlast the start of the fixture under a sanitizer on a loaded host.
set(hang_deadline 10)
set(deadline 30)

expect(accepted hang timeout ${hang_deadline} "accepted: timeout")
expect(refused hang ceiling ${hang_deadline} "expected the symptom ceiling, but the child showed timeout")
expect(refused hang_after_finish timeout ${hang_deadline} "but the child showed no known symptom")

expect(accepted ceiling ceiling ${deadline} "accepted: ceiling")
expect(refused ceiling timeout ${deadline} "expected the symptom timeout, but the child showed ceiling")
expect(refused wrong_exit ceiling ${deadline} "but the child showed no known symptom")
expect(refused unexplained_exit ceiling ${deadline} "but the child showed no known symptom")

expect(refused finish timeout ${deadline} "the defect no longer reproduces")
expect(refused finish ceiling ${deadline} "the defect no longer reproduces")
expect(refused unreached ceiling ${deadline} "the child failed before the suspect call")

expect(refused hang crash ${hang_deadline} "must be timeout or ceiling, not 'crash'")
