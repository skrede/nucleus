set(NUCLEUS_VETTED_GNU 14)
set(NUCLEUS_VETTED_Clang 23)
set(NUCLEUS_VETTED_AppleClang 21)

# A compiler newer than every gating CI leg brings warnings nobody has triaged yet, so its new
# diagnostics are reported without failing a build that would otherwise complete.
function(nucleus_werror_default out lowered)
    set(default OFF)
    if(nucleus_IS_TOP_LEVEL)
        set(default ON)
    endif()
    string(REGEX MATCH "^[0-9]+" major "${CMAKE_CXX_COMPILER_VERSION}")
    set(vetted "${NUCLEUS_VETTED_${CMAKE_CXX_COMPILER_ID}}")
    set(${lowered} OFF PARENT_SCOPE)
    if(default AND vetted AND major GREATER vetted)
        set(default OFF)
        set(${lowered} ON PARENT_SCOPE)
    endif()
    set(${out} ${default} PARENT_SCOPE)
endfunction()

# The only switch that adds -Werror or /WX. A project pulling nucleus in through add_subdirectory()
# or FetchContent never gets it unless it passes -DNUCLEUS_WERROR=ON itself.
nucleus_werror_default(nucleus_werror_initial nucleus_werror_lowered)
option(NUCLEUS_WERROR "Treat warnings as errors for first-party targets" ${nucleus_werror_initial})

if(nucleus_werror_lowered AND NOT NUCLEUS_WERROR)
    string(REGEX MATCH "^[0-9]+" nucleus_compiler_major "${CMAKE_CXX_COMPILER_VERSION}")
    message(STATUS "nucleus: ${CMAKE_CXX_COMPILER_ID} ${nucleus_compiler_major} is newer than the newest "
                   "vetted ${CMAKE_CXX_COMPILER_ID} (${NUCLEUS_VETTED_${CMAKE_CXX_COMPILER_ID}}); "
                   "warnings are not errors unless -DNUCLEUS_WERROR=ON is passed")
endif()
