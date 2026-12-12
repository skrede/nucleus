# Includes the real module rather than a copy, so the check reads the resolution a configure
# performs and can be pointed at any revision's tree through NUCLEUS_ROOT.
cmake_minimum_required(VERSION 3.25)

foreach(required NUCLEUS_ROOT NUCLEUS_EXPECT_WERROR CMAKE_CXX_COMPILER_ID CMAKE_CXX_COMPILER_VERSION)
    if("${${required}}" STREQUAL "")
        message(FATAL_ERROR "${required} must be defined and non-empty")
    endif()
endforeach()
if(NOT DEFINED nucleus_IS_TOP_LEVEL)
    message(FATAL_ERROR "nucleus_IS_TOP_LEVEL must be defined")
endif()
if(NOT NUCLEUS_EXPECT_WERROR MATCHES "^(ON|OFF)$")
    message(FATAL_ERROR "NUCLEUS_EXPECT_WERROR must be ON or OFF: '${NUCLEUS_EXPECT_WERROR}'")
endif()

include(${NUCLEUS_ROOT}/cmake/buildflags.cmake)

set(resolved OFF)
if(NUCLEUS_WERROR)
    set(resolved ON)
endif()
set(subject "${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION} (top level: ${nucleus_IS_TOP_LEVEL})")
if(NOT "${resolved}" STREQUAL "${NUCLEUS_EXPECT_WERROR}")
    message(FATAL_ERROR "NUCLEUS_WERROR resolved ${resolved}, expected ${NUCLEUS_EXPECT_WERROR}, for ${subject}")
endif()
message(STATUS "werror ceiling check: ${subject} resolves NUCLEUS_WERROR ${resolved} as expected")
