# Passes only when the compile-refusal wrapper rejects a control fixture and gives the expected reason.
#
# Invoke: cmake -DNUCLEUS_WRAPPER=<script> -DNUCLEUS_BUILD_DIR=<dir> -DNUCLEUS_TARGET=<target>
#               -DNUCLEUS_CONFIG=<cfg> -DNUCLEUS_REASON=<substring> -P self_test.cmake

foreach(required NUCLEUS_WRAPPER NUCLEUS_BUILD_DIR NUCLEUS_TARGET NUCLEUS_REASON)
    if(NOT DEFINED ${required})
        message(FATAL_ERROR "${required} must be defined")
    endif()
endforeach()

execute_process(
    COMMAND "${CMAKE_COMMAND}"
        "-DNUCLEUS_BUILD_DIR=${NUCLEUS_BUILD_DIR}"
        "-DNUCLEUS_TARGET=${NUCLEUS_TARGET}"
        "-DNUCLEUS_CONFIG=${NUCLEUS_CONFIG}"
        "-DNUCLEUS_EXPECT=a diagnostic that no control fixture prints"
        -P "${NUCLEUS_WRAPPER}"
    RESULT_VARIABLE wrapper_result
    OUTPUT_VARIABLE wrapper_stdout
    ERROR_VARIABLE  wrapper_stderr)

set(wrapper_output "${wrapper_stdout}${wrapper_stderr}")

if(wrapper_result EQUAL 0)
    message("${wrapper_output}")
    message(FATAL_ERROR "the wrapper accepted '${NUCLEUS_TARGET}'")
endif()

# message(FATAL_ERROR) wraps its text, so a reason can be split across lines.
string(REGEX REPLACE "[ \t\r\n]+" " " collapsed "${wrapper_output}")
string(FIND "${collapsed}" "${NUCLEUS_REASON}" position)
if(position EQUAL -1)
    message("${wrapper_output}")
    message(FATAL_ERROR "the wrapper rejected '${NUCLEUS_TARGET}', but not because '${NUCLEUS_REASON}'")
endif()
