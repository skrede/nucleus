# Runs a child that reproduces a hang or an unbounded allocation and accepts one named symptom, so a child that
# crashes, breaks in its setup or finishes turns the test red.
#
# The child prints "reached: <stage>" just before the suspect call and "finished: <outcome>" after it.
#   timeout: the deadline passed between the two lines
#   ceiling: the child printed "symptom: allocation ceiling passed" and exited with 86
#
# Usage: cmake -DNUCLEUS_CHILD=<executable> -DNUCLEUS_ARGUMENT=<its argument> -DNUCLEUS_SYMPTOM=<timeout|ceiling>
#              -DNUCLEUS_DEADLINE=<seconds> -P tests/cmake/expect_symptom.cmake

cmake_minimum_required(VERSION 3.25)

foreach(required NUCLEUS_CHILD NUCLEUS_ARGUMENT NUCLEUS_DEADLINE)
    if("${${required}}" STREQUAL "")
        message(FATAL_ERROR "${required} must be defined and non-empty")
    endif()
endforeach()
if(NOT "${NUCLEUS_SYMPTOM}" MATCHES "^(timeout|ceiling)$")
    message(FATAL_ERROR "NUCLEUS_SYMPTOM must be timeout or ceiling, not '${NUCLEUS_SYMPTOM}'")
endif()

execute_process(
    COMMAND "${NUCLEUS_CHILD}" "${NUCLEUS_ARGUMENT}"
    TIMEOUT "${NUCLEUS_DEADLINE}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE  error)
message(STATUS "the child ended with '${result}' and printed:\n${output}${error}")

if(NOT "${output}" MATCHES "(^|\n)reached: ")
    message(FATAL_ERROR "the child failed before the suspect call")
endif()
set(finished FALSE)
if("${output}" MATCHES "\nfinished: ")
    set(finished TRUE)
endif()

set(seen "no known symptom")
if("${result}" MATCHES "timeout" AND NOT finished)
    set(seen "timeout")
elseif("${result}" STREQUAL "86" AND "${output}" MATCHES "\nsymptom: allocation ceiling passed")
    set(seen "ceiling")
elseif("${result}" STREQUAL "0" AND finished)
    message(FATAL_ERROR "the defect no longer reproduces; delete this entry")
endif()

if(NOT seen STREQUAL NUCLEUS_SYMPTOM)
    message(FATAL_ERROR "expected the symptom ${NUCLEUS_SYMPTOM}, but the child showed ${seen}")
endif()
message(STATUS "accepted: ${seen}")
