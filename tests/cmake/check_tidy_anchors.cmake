# clang-tidy analyzes only the headers a compiled translation unit reaches, so every module keeps one
# anchor unit, lib/<module>/src/nucleus/<module>/tidy_anchor.cpp, that includes each of its public
# headers. This check fails, naming every public header its module's anchor does not include.
#
# Usage: cmake -DNUCLEUS_ROOT=<repo> -P tests/cmake/check_tidy_anchors.cmake

cmake_minimum_required(VERSION 3.25)

if(NOT DEFINED NUCLEUS_ROOT)
    get_filename_component(NUCLEUS_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
endif()

function(anchored_headers out anchor)
    set(headers "")
    if(EXISTS "${anchor}")
        file(STRINGS "${anchor}" lines REGEX "^#include \"")
        foreach(line IN LISTS lines)
            string(REGEX REPLACE "^#include \"([^\"]+)\".*$" "\\1" header "${line}")
            list(APPEND headers "${header}")
        endforeach()
    endif()
    set(${out} "${headers}" PARENT_SCOPE)
endfunction()

set(checked 0)
set(unanchored "")
file(GLOB modules RELATIVE "${NUCLEUS_ROOT}/lib" "${NUCLEUS_ROOT}/lib/*/include")
foreach(module_include IN LISTS modules)
    get_filename_component(module "${module_include}" DIRECTORY)
    set(include_root "${NUCLEUS_ROOT}/lib/${module}/include")
    file(GLOB_RECURSE headers RELATIVE "${include_root}" "${include_root}/nucleus/*.h")
    list(SORT headers)
    anchored_headers(included "${NUCLEUS_ROOT}/lib/${module}/src/nucleus/${module}/tidy_anchor.cpp")
    foreach(header IN LISTS headers)
        math(EXPR checked "${checked} + 1")
        if(NOT header IN_LIST included)
            list(APPEND unanchored "lib/${module}/include/${header}")
        endif()
    endforeach()
endforeach()

if(checked EQUAL 0)
    message(FATAL_ERROR "no public header found under ${NUCLEUS_ROOT}/lib/*/include/nucleus")
endif()
if(unanchored)
    list(JOIN unanchored "\n  " listing)
    message(FATAL_ERROR "clang-tidy never analyzes these public headers; include each in "
                        "lib/<module>/src/nucleus/<module>/tidy_anchor.cpp:\n  ${listing}")
endif()
message(STATUS "all ${checked} public headers are included by their module's tidy anchor")
