# NUCLEUS_EXPECTED_REFUSAL is a text the refusal must contain, or "none" where the configuration is accepted.
cmake_minimum_required(VERSION 3.25)

foreach(required NUCLEUS_ROOT NUCLEUS_COMPILER_ID NUCLEUS_SYSTEM NUCLEUS_SANITIZED NUCLEUS_TESTED
        NUCLEUS_EXPECTED_REFUSAL)
    if("${${required}}" STREQUAL "")
        message(FATAL_ERROR "${required} must be defined and non-empty")
    endif()
endforeach()

include(${NUCLEUS_ROOT}/cmake/fuzzing.cmake)

nucleus_fuzzing_refusal(refusal ${NUCLEUS_COMPILER_ID} ${NUCLEUS_SYSTEM} ${NUCLEUS_SANITIZED} ${NUCLEUS_TESTED})
set(subject "${NUCLEUS_COMPILER_ID} on ${NUCLEUS_SYSTEM} (NUCLEUS_BUILD_SANITIZER: ${NUCLEUS_SANITIZED}, \
NUCLEUS_BUILD_TESTS: ${NUCLEUS_TESTED})")
if(NUCLEUS_EXPECTED_REFUSAL STREQUAL "none")
    if(NOT refusal STREQUAL "")
        message(FATAL_ERROR "${subject} must be accepted, but was refused with: ${refusal}")
    endif()
    message(STATUS "fuzzing refusal check: ${subject} is accepted")
    return()
endif()

foreach(text NUCLEUS_BUILD_FUZZERS "${NUCLEUS_EXPECTED_REFUSAL}")
    string(FIND "${refusal}" "${text}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "${subject} must be refused with '${text}', but the refusal is '${refusal}'")
    endif()
endforeach()
message(STATUS "fuzzing refusal check: ${subject} is refused as expected")
