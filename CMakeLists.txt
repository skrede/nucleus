cmake_minimum_required(VERSION 3.25)
project(nucleus VERSION 0.4.3 LANGUAGES CXX)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

option(NUCLEUS_BUILD_TESTS "Build tests" OFF)
option(NUCLEUS_BUILD_EXAMPLES "Build examples" OFF)
option(NUCLEUS_BUILD_SANITIZER "Build with AddressSanitizer" OFF)
option(NUCLEUS_COVERAGE "Instrument the library and tests for coverage (gcc/clang)" OFF)
option(NUCLEUS_FETCH_TEST_DEPS "Fetch test dependencies (Catch2) via FetchContent" ON)

# Nucleus's own install and export rules, and nothing a dependency emits. The default follows
# nucleus_IS_TOP_LEVEL because a project that vendors nucleus and installs its own targets must
# not be forced to leave a transitive dependency's install rules enabled just to satisfy an
# export set that dependency is not in.
option(NUCLEUS_INSTALL "Generate nucleus install and export rules" ${nucleus_IS_TOP_LEVEL})

# Repo-local hook wiring, written to this clone's .git/config only. The default
# follows nucleus_IS_TOP_LEVEL for the same reason NUCLEUS_WERROR's does: a project
# that pulls nucleus in via add_subdirectory()/FetchContent must never have its own
# hook path rewritten by a dependency. A core.hooksPath that is already pointing
# somewhere else is left alone -- a developer's existing hook setup outranks this one.
option(NUCLEUS_INSTALL_GIT_HOOKS "Point core.hooksPath at .githooks for this clone"
       ${nucleus_IS_TOP_LEVEL})

if(NUCLEUS_INSTALL_GIT_HOOKS AND EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/.git)
    execute_process(COMMAND git config --get core.hooksPath
                    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                    OUTPUT_VARIABLE nucleus_hooks_path OUTPUT_STRIP_TRAILING_WHITESPACE
                    ERROR_QUIET)
    if(nucleus_hooks_path STREQUAL "" OR nucleus_hooks_path STREQUAL ".githooks")
        execute_process(COMMAND git config core.hooksPath .githooks
                        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
        message(STATUS "nucleus: core.hooksPath points at .githooks for this clone")
    else()
        message(STATUS "nucleus: core.hooksPath is already '${nucleus_hooks_path}' "
                       "-- leaving it as it is")
    endif()
endif()

include(cmake/buildflags.cmake)
include(cmake/fuzzing.cmake)

# ---------------------------------------------------------------------------
# Diagnostic formatting backend
#
# std::format is the interface vocabulary, but libc++/Apple Clang historically
# lagged on it. Probe for a usable std::format; if the standard library lacks it, pull
# {fmt} (the reference implementation) so the format() seam stays buildable. The
# probe runs here, before add_subdirectory(lib), so its result and the recorded
# NUCLEUS_FMT_REQUIRED stay in this scope for the package config below; the fmt
# link itself is wired onto nucleus_core inside lib/CMakeLists.txt.
# ---------------------------------------------------------------------------
include(CheckCXXSourceCompiles)
# The probe inherits CMAKE_CXX_STANDARD 20 from buildflags.cmake above, so
# try_compile picks the right per-compiler standard flag (-std=c++20 vs
# /std:c++20) on every toolchain.
# libc++ can define __cpp_lib_format while a deployment target below macOS 13.3
# marks floating-point formatting unavailable, so the probe formats a double. Its result
# is cached under a name 0.4.1's __cpp_lib_format probe never used, so an existing build
# tree probes again rather than keeping that probe's answer.
check_cxx_source_compiles(
    "#include <format>
     int main() { return static_cast<int>(std::format(\"{}\", 1.5).size()); }"
    NUCLEUS_HAVE_STD_FORMAT_FLOAT
)

# The lowest version of each dependency this build accepts. One number reaches both the
# discovery call and the installed package config, so the build cannot accept a version the
# generated config would then refuse.
set(NUCLEUS_PUGIXML_VERSION 1.15)
set(NUCLEUS_FMT_VERSION 11)

# Whether {fmt} is part of the link interface. When the fallback is active, fmt
# appears PUBLICly (the fallback lives in a public header), so the installed
# package config must find_dependency(fmt) for the exported reference to resolve
# downstream. Recorded here and consumed by the config template below.
set(NUCLEUS_FMT_REQUIRED FALSE)

if(NOT NUCLEUS_HAVE_STD_FORMAT_FLOAT)
    include(FetchContent)
    FetchContent_Declare(
        fmt
        GIT_REPOSITORY https://github.com/fmtlib/fmt.git
        # 11.0.2, pinned to the commit so a moved tag cannot change the build
        GIT_TAG 0c9fce2ffefecfdce794e1859584e25877b7b592
        # SYSTEM: fmt headers are third-party; consume them as system includes so
        # their internals never trip our curated -Weverything/-Werror.
        SYSTEM
        FIND_PACKAGE_ARGS ${NUCLEUS_FMT_VERSION} NAMES fmt
    )
    FetchContent_MakeAvailable(fmt)
    # A discovered package leaves its version here; a populated subproject sets its own
    # version only inside the directory it was added in. fmt's project() is FMT and carries
    # no VERSION, so the version it publishes is FMT_VERSION.
    if(NOT fmt_VERSION AND fmt_SOURCE_DIR)
        get_directory_property(fmt_VERSION
                               DIRECTORY ${fmt_SOURCE_DIR} DEFINITION FMT_VERSION)
    endif()
    if(NOT fmt_VERSION)
        message(FATAL_ERROR "the fmt version in use could not be read; refusing to build "
                            "against a dependency whose version went unchecked")
    elseif(fmt_VERSION VERSION_LESS NUCLEUS_FMT_VERSION)
        message(FATAL_ERROR "fmt ${fmt_VERSION} is below the required "
                            "${NUCLEUS_FMT_VERSION}")
    endif()
    set(NUCLEUS_FMT_REQUIRED TRUE)
endif()

# Whether the XML module (and thus its pugixml dependency) is built and installed.
# The module lives in lib/xml and flips this via PARENT_SCOPE when built; the
# package config consumes it to decide whether to find_dependency(pugixml).
option(NUCLEUS_BUILD_SOURCE_XML "Build the XML source module (fetches pugixml)" ON)
set(NUCLEUS_XML_INSTALLED FALSE)

# ---------------------------------------------------------------------------
# Per-target library tree
#
# lib/ stands up each module (core, then the format modules) behind one
# nucleus_add_module() helper. core's EXPORT_NAME is nucleus, so the installed
# export keeps defining nucleus::nucleus for existing consumers. The format
# modules (xml today; env/args/runtime next) link core but core cannot see them.
# ---------------------------------------------------------------------------
add_subdirectory(lib)

# ---------------------------------------------------------------------------
# Install / export
# ---------------------------------------------------------------------------
# The single export set; each module joined it via nucleus_add_module(). Generated
# once here so it sees every installed target (core + any format modules).
if(NUCLEUS_INSTALL)
    install(EXPORT nucleus-targets
        FILE nucleus-targets.cmake
        NAMESPACE nucleus::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/nucleus
    )

    # ---------------------------------------------------------------------------
    # Package config
    #
    # Generate and install the find_package(nucleus) entry point. Without these a
    # consumer's find_package(nucleus) fails even though the targets export exists.
    # The config includes the targets export and, when the XML module is part of
    # this install, requires pugixml so the exported $<LINK_ONLY:pugixml::pugixml>
    # reference resolves for adopters. Emitted last so NUCLEUS_XML_INSTALLED is
    # final.
    # ---------------------------------------------------------------------------
    configure_package_config_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/cmake/nucleus-config.cmake.in
        ${CMAKE_CURRENT_BINARY_DIR}/nucleus-config.cmake
        INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/nucleus
    )
    write_basic_package_version_file(
        ${CMAKE_CURRENT_BINARY_DIR}/nucleus-config-version.cmake
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMinorVersion
    )
    install(FILES
        ${CMAKE_CURRENT_BINARY_DIR}/nucleus-config.cmake
        ${CMAKE_CURRENT_BINARY_DIR}/nucleus-config-version.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/nucleus
    )

    # Apache-2.0 section 4(a) requires the license to travel with every distributed copy, and an
    # installed tree is a distributed copy -- a binary redistributor has nothing else to carry.
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/licenses/nucleus
    )
endif()

if(NUCLEUS_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(NUCLEUS_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()
