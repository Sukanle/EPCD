cmake_minimum_required(VERSION 3.20)
project(EPCD VERSION 0.1.0 LANGUAGES CXX)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(EPCD_IS_TOP_LEVEL ON)
else()
    set(EPCD_IS_TOP_LEVEL OFF)
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
if(POLICY CMP0097)
    # An empty GIT_SUBMODULES below means "none": ABIX's submodules are
    # initialized explicitly after the checkout so their URLs can be rewritten.
    cmake_policy(SET CMP0097 NEW)
endif()

if(EPCD_IS_TOP_LEVEL)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)

    if(MSVC)
        add_compile_options(/utf-8 /permissive- /W4)
    else()
        add_compile_options(-Wall -Wextra -Wpedantic)
    endif()
endif()

option(EPCD_BUILD_TESTS "Build the EPCD core test suite" ${EPCD_IS_TOP_LEVEL})
option(EPCD_BUILD_BENCHMARKS "Build the EPCD error-path benchmark suite" OFF)
option(EPCD_INSTALL "Generate EPCD install rules" ${EPCD_IS_TOP_LEVEL})
option(EPCD_BUILD_INTERFACE "Build the ABIX Interface adapter target" ON)
set(EPCD_ABIX_REPOSITORY
    "https://github.com/Sukanle/ABIX.git"
    CACHE STRING "ABIX Git repository fetched when find_package(ABIX) fails")
set(EPCD_ABIX_TAG "v0.4.0" CACHE STRING "ABIX Git tag or commit to fetch")
# Fetched checkouts are cached outside the build tree so cleaning or recreating
# it does not trigger another clone. The directory is untracked except for its
# README; delete the checkout (or the whole directory) to refetch.
set(EPCD_DEPENDENCIES_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/dependencies"
    CACHE PATH "Directory holding FetchContent dependency checkouts")

# ---------------------------------------------------------------------------
# SKL low-level runtime profile
#
# SKL_RUNTIME_PROFILE is shared by every low-level SKL component (ABIX, EPCD,
# and future foundation libraries). It is not an application-level option:
# applications use their own profile variable and map it when consuming SKL.
# A component may set SKL_RUNTIME_PROFILE, but once set every low-level
# component uses the same value; there is no per-library STL/non-STL mix.
#
#   stl : STL synchronization and other standard facilities are allowed
#   c   : no std::mutex / std::condition_variable / STL containers
# ---------------------------------------------------------------------------
set(SKL_RUNTIME_PROFILE "" CACHE STRING "SKL low-level runtime profile shared by ABIX/EPCD: stl or c")
set_property(CACHE SKL_RUNTIME_PROFILE PROPERTY STRINGS stl c)

if(SKL_RUNTIME_PROFILE STREQUAL "")
    if(DEFINED ABIX_RUNTIME_PROFILE AND NOT "${ABIX_RUNTIME_PROFILE}" STREQUAL "")
        if(ABIX_RUNTIME_PROFILE STREQUAL "c")
            set(SKL_RUNTIME_PROFILE "c" CACHE STRING "" FORCE)
        else()
            set(SKL_RUNTIME_PROFILE "stl" CACHE STRING "" FORCE)
        endif()
    else()
        set(SKL_RUNTIME_PROFILE "stl" CACHE STRING "" FORCE)
    endif()
endif()

if(SKL_RUNTIME_PROFILE STREQUAL "default")
    set(SKL_RUNTIME_PROFILE "stl" CACHE STRING "" FORCE)
endif()
if(NOT SKL_RUNTIME_PROFILE STREQUAL "stl" AND NOT SKL_RUNTIME_PROFILE STREQUAL "c")
    message(FATAL_ERROR "SKL_RUNTIME_PROFILE must be 'stl' or 'c', got '${SKL_RUNTIME_PROFILE}'")
endif()

# ABIX_RUNTIME_PROFILE remains the compatibility spelling understood by the
# fetched/installed ABIX package. It is derived from the shared profile.
if(SKL_RUNTIME_PROFILE STREQUAL "c")
    set(ABIX_RUNTIME_PROFILE "c" CACHE STRING "" FORCE)
else()
    set(ABIX_RUNTIME_PROFILE "default" CACHE STRING "" FORCE)
endif()

# RTTI / exception policy follows the same low-level ecosystem rule. ON means
# the facility is disabled. ABIX_RUNTIME_NO_* remains a compatibility input.
set(SKL_RUNTIME_NO_EXCEPTIONS "" CACHE STRING "SKL low-level runtime: ON disables C++ exceptions")
set(SKL_RUNTIME_NO_RTTI "" CACHE STRING "SKL low-level runtime: ON disables RTTI")
set_property(CACHE SKL_RUNTIME_NO_EXCEPTIONS PROPERTY STRINGS ON OFF)
set_property(CACHE SKL_RUNTIME_NO_RTTI PROPERTY STRINGS ON OFF)

if(SKL_RUNTIME_NO_EXCEPTIONS STREQUAL "")
    if(DEFINED ABIX_RUNTIME_NO_EXCEPTIONS AND NOT "${ABIX_RUNTIME_NO_EXCEPTIONS}" STREQUAL "")
        if(ABIX_RUNTIME_NO_EXCEPTIONS)
            set(SKL_RUNTIME_NO_EXCEPTIONS "ON" CACHE STRING "" FORCE)
        else()
            set(SKL_RUNTIME_NO_EXCEPTIONS "OFF" CACHE STRING "" FORCE)
        endif()
    else()
        set(SKL_RUNTIME_NO_EXCEPTIONS "ON" CACHE STRING "" FORCE)
    endif()
endif()
if(SKL_RUNTIME_NO_RTTI STREQUAL "")
    if(DEFINED ABIX_RUNTIME_NO_RTTI AND NOT "${ABIX_RUNTIME_NO_RTTI}" STREQUAL "")
        if(ABIX_RUNTIME_NO_RTTI)
            set(SKL_RUNTIME_NO_RTTI "ON" CACHE STRING "" FORCE)
        else()
            set(SKL_RUNTIME_NO_RTTI "OFF" CACHE STRING "" FORCE)
        endif()
    else()
        set(SKL_RUNTIME_NO_RTTI "ON" CACHE STRING "" FORCE)
    endif()
endif()
if(NOT SKL_RUNTIME_NO_EXCEPTIONS STREQUAL "ON" AND NOT SKL_RUNTIME_NO_EXCEPTIONS STREQUAL "OFF")
    message(FATAL_ERROR "SKL_RUNTIME_NO_EXCEPTIONS must be 'ON' or 'OFF'")
endif()
if(NOT SKL_RUNTIME_NO_RTTI STREQUAL "ON" AND NOT SKL_RUNTIME_NO_RTTI STREQUAL "OFF")
    message(FATAL_ERROR "SKL_RUNTIME_NO_RTTI must be 'ON' or 'OFF'")
endif()

if(SKL_RUNTIME_NO_EXCEPTIONS STREQUAL "ON")
    set(ABIX_RUNTIME_NO_EXCEPTIONS ON CACHE BOOL "" FORCE)
else()
    set(ABIX_RUNTIME_NO_EXCEPTIONS OFF CACHE BOOL "" FORCE)
endif()
if(SKL_RUNTIME_NO_RTTI STREQUAL "ON")
    set(ABIX_RUNTIME_NO_RTTI ON CACHE BOOL "" FORCE)
else()
    set(ABIX_RUNTIME_NO_RTTI OFF CACHE BOOL "" FORCE)
endif()

function(epcd_apply_runtime_contract target)
    if(SKL_RUNTIME_NO_EXCEPTIONS STREQUAL "ON")
        if(MSVC)
            target_compile_options(${target} PRIVATE /EHs-c-)
            target_compile_definitions(${target} PRIVATE _HAS_EXCEPTIONS=0)
        else()
            target_compile_options(${target} PRIVATE -fno-exceptions)
        endif()
    endif()
    if(SKL_RUNTIME_NO_RTTI STREQUAL "ON")
        if(MSVC)
            target_compile_options(${target} PRIVATE /GR-)
        else()
            target_compile_options(${target} PRIVATE -fno-rtti)
        endif()
    endif()
endfunction()

# EPCD::Core is the ABIX-free identity and provider implementation. Templates
# and constexpr values stay in include/; non-template implementations live in src/.
add_library(epcd_core STATIC
    src/SKL/EPCD/Provider/ErrorCategory.cpp
    src/SKL/EPCD/Provider/StaticCategory.cpp)
add_library(EPCD::Core ALIAS epcd_core)
set_target_properties(epcd_core PROPERTIES
    EXPORT_NAME Core
    POSITION_INDEPENDENT_CODE ON)
target_compile_features(epcd_core PUBLIC cxx_std_17)
target_include_directories(
    epcd_core
    PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
           $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
if(SKL_RUNTIME_PROFILE STREQUAL "c")
    target_compile_definitions(epcd_core PUBLIC SKL_EPCD_PROFILE_C=1)
else()
    target_compile_definitions(epcd_core PUBLIC SKL_EPCD_USE_STL=1)
endif()
if(SKL_RUNTIME_NO_EXCEPTIONS STREQUAL "ON")
    target_compile_definitions(epcd_core PUBLIC SKL_EPCD_NO_EXCEPTIONS=1)
endif()
if(SKL_RUNTIME_NO_RTTI STREQUAL "ON")
    target_compile_definitions(epcd_core PUBLIC SKL_EPCD_NO_RTTI=1)
endif()
epcd_apply_runtime_contract(epcd_core)

set(EPCD_WITH_INTERFACE OFF)
if(EPCD_BUILD_INTERFACE)
    # Prefer an installed ABIX package. When it is absent, reuse a cached
    # checkout from ./dependencies or FetchContent-clone it there. The checkout
    # is intentionally untracked so clean builds do not download it again.
    if(NOT TARGET ABIX::runtime)
        find_package(ABIX 0.4.0 CONFIG QUIET COMPONENTS runtime)
    endif()

    if(NOT TARGET ABIX::runtime)
        find_package(Git QUIET)
        if(NOT GIT_EXECUTABLE)
            message(FATAL_ERROR "git is required to fetch ABIX")
        endif()

        # ABIX is consumed as a runtime-only subproject: no tests, benchmarks,
        # DLL variants or install rules are generated from the fetched checkout.
        # Its bundled MICS is added by ABIX itself, so keep MICS build-tree-only.
        set(ABIX_BUILD_RUNTIME_ONLY
            ON
            CACHE BOOL "Build only the header-only ABIX runtime" FORCE)
        set(ABIX_INSTALL OFF CACHE BOOL "Do not generate ABIX install rules" FORCE)
        set(MICS_INSTALL OFF CACHE BOOL "Do not generate MICS install rules" FORCE)
        set(MICS_BUILD_TESTS OFF CACHE BOOL "Do not build MICS tests" FORCE)

        if(DEFINED FETCHCONTENT_SOURCE_DIR_ABIX
           AND NOT "${FETCHCONTENT_SOURCE_DIR_ABIX}" STREQUAL "")
            set(_epcd_abix_source_dir "${FETCHCONTENT_SOURCE_DIR_ABIX}")
            message(STATUS "Using ABIX source override ${_epcd_abix_source_dir}")
        elseif(EXISTS "${EPCD_DEPENDENCIES_DIR}/ABIX/CMakeLists.txt")
            set(_epcd_abix_source_dir "${EPCD_DEPENDENCIES_DIR}/ABIX")
            message(STATUS
                "ABIX package not found; using existing checkout at ${_epcd_abix_source_dir} (delete it to refetch)")
        else()
            set(_epcd_abix_source_dir "${EPCD_DEPENDENCIES_DIR}/ABIX")
            message(STATUS
                "ABIX package not found; fetching ${EPCD_ABIX_REPOSITORY} (${EPCD_ABIX_TAG}) into ${EPCD_DEPENDENCIES_DIR}")
            include(FetchContent)
            # Populate ABIX without its submodules and without adding it yet:
            # its .gitmodules uses SSH URLs, which fail on machines without
            # GitHub SSH credentials. The rewritten submodules are initialized
            # below, then ABIX is added as a subproject.
            FetchContent_Declare(
                abix
                GIT_REPOSITORY "${EPCD_ABIX_REPOSITORY}"
                GIT_TAG "${EPCD_ABIX_TAG}"
                GIT_SHALLOW TRUE
                GIT_SUBMODULES ""
                GIT_PROGRESS TRUE
                SOURCE_DIR "${_epcd_abix_source_dir}"
                SOURCE_SUBDIR "epcd-deferred-subproject")
            FetchContent_MakeAvailable(abix)
        endif()

        # Rewrite every SSH submodule URL in .gitmodules to HTTPS in the local
        # repository config before initializing the submodules. Local source
        # overrides without a Git checkout have nothing to initialize.
        if(EXISTS "${_epcd_abix_source_dir}/.gitmodules")
            execute_process(
                COMMAND ${GIT_EXECUTABLE} config -f .gitmodules --get-regexp "^submodule\\..*\\.url$"
                WORKING_DIRECTORY "${_epcd_abix_source_dir}"
                OUTPUT_VARIABLE _epcd_abix_submodule_urls
                OUTPUT_STRIP_TRAILING_WHITESPACE)
            string(REPLACE "\n" ";" _epcd_abix_submodule_urls "${_epcd_abix_submodule_urls}")
            foreach(_epcd_abix_submodule_url IN LISTS _epcd_abix_submodule_urls)
                if(_epcd_abix_submodule_url MATCHES
                   "^submodule\\.([^.]+)\\.url git@github\\.com:(.+)$")
                    execute_process(
                        COMMAND ${GIT_EXECUTABLE} config "submodule.${CMAKE_MATCH_1}.url"
                                "https://github.com/${CMAKE_MATCH_2}"
                        WORKING_DIRECTORY "${_epcd_abix_source_dir}")
                endif()
            endforeach()
            unset(_epcd_abix_submodule_urls)

            execute_process(
                COMMAND ${GIT_EXECUTABLE} submodule update --init --recursive
                WORKING_DIRECTORY "${_epcd_abix_source_dir}"
                RESULT_VARIABLE _epcd_abix_submodule_result)
            if(NOT _epcd_abix_submodule_result EQUAL 0)
                message(FATAL_ERROR
                    "Failed to initialize the ABIX submodules in ${_epcd_abix_source_dir}")
            endif()
        endif()

        add_subdirectory("${_epcd_abix_source_dir}" "${CMAKE_BINARY_DIR}/dependencies/ABIX")
    endif()

    if(NOT TARGET ABIX::runtime)
        message(FATAL_ERROR
            "ABIX::runtime was not provided. Install ABIX with its CMake package, "
            "check GitHub access, or override EPCD_ABIX_REPOSITORY.")
    endif()

    # ABIX's contract API is header-only; its runtime libraries arrive through
    # ABIX::runtime. Collect the build-tree include roots from ABIX::runtime and
    # MICS::MICS; EPCDConfig adds the installed ABIX package.
    set(_epcd_abix_includes "")
    foreach(_abix_dependency ABIX::runtime MICS::MICS)
        if(TARGET ${_abix_dependency})
            get_target_property(_abix_dep_includes ${_abix_dependency} INTERFACE_INCLUDE_DIRECTORIES)
            if(_abix_dep_includes)
                foreach(_abix_include IN LISTS _abix_dep_includes)
                    if(_abix_include MATCHES "^\\$<BUILD_INTERFACE:(.*)>$")
                        list(APPEND _epcd_abix_includes "${CMAKE_MATCH_1}")
                    elseif(_abix_include MATCHES "^\\$<INSTALL_INTERFACE:.*>$")
                        # The installed ABIX package supplies this path later.
                    else()
                        list(APPEND _epcd_abix_includes "${_abix_include}")
                    endif()
                endforeach()
            endif()
        endif()
    endforeach()
    list(REMOVE_DUPLICATES _epcd_abix_includes)

    if(NOT _epcd_abix_includes)
        message(FATAL_ERROR "Could not determine ABIX/MICS include directories")
    endif()

    # An installed ABIX package cannot be rebuilt by EPCD. Detect its profile
    # from the exported target and fail clearly on a mixed-profile build. A
    # fetched ABIX is configured from the same SKL_RUNTIME_PROFILE and will
    # always match.
    set(_epcd_abix_runtime_profile "stl")
    get_target_property(_epcd_abix_defs ABIX::runtime INTERFACE_COMPILE_DEFINITIONS)
    if(_epcd_abix_defs)
        foreach(_epcd_abix_def IN LISTS _epcd_abix_defs)
            if(_epcd_abix_def MATCHES "^SKL_ABIX_PROFILE_C(=1)?$")
                set(_epcd_abix_runtime_profile "c")
            endif()
        endforeach()
    endif()
    if(NOT _epcd_abix_runtime_profile STREQUAL SKL_RUNTIME_PROFILE)
        message(FATAL_ERROR
            "SKL_RUNTIME_PROFILE=${SKL_RUNTIME_PROFILE}, but ABIX::runtime was built with the "
            "${_epcd_abix_runtime_profile} profile. Rebuild ABIX with the same SKL_RUNTIME_PROFILE "
            "or select the installed profile explicitly.")
    endif()

    add_library(epcd_interface STATIC
        src/SKL/EPCD/Interface/CategoryRegistry.cpp
        src/SKL/EPCD/Interface/ErrorCategory.cpp)
    add_library(EPCD::Interface ALIAS epcd_interface)
    set_target_properties(epcd_interface PROPERTIES
        EXPORT_NAME Interface
        POSITION_INDEPENDENT_CODE ON)
    target_compile_features(epcd_interface PUBLIC cxx_std_17)
    target_link_libraries(epcd_interface PUBLIC epcd_core $<BUILD_INTERFACE:ABIX::runtime>)
    epcd_apply_runtime_contract(epcd_interface)
    if(SKL_RUNTIME_PROFILE STREQUAL "c")
        find_package(Threads REQUIRED)
        target_compile_definitions(epcd_interface PUBLIC SKL_ABIX_PROFILE_C=1)
        target_link_libraries(epcd_interface PUBLIC Threads::Threads)
    endif()
    foreach(_abix_include IN LISTS _epcd_abix_includes)
        target_include_directories(epcd_interface PUBLIC $<BUILD_INTERFACE:${_abix_include}>)
    endforeach()

    set(EPCD_WITH_INTERFACE ON)
endif()

if(EPCD_BUILD_TESTS)
    enable_testing()
    add_subdirectory(test)
endif()

if(EPCD_BUILD_BENCHMARKS)
    add_subdirectory(bench)
endif()

if(EPCD_INSTALL)
    install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
    install(
        TARGETS epcd_core
        EXPORT EPCDTargets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    if(EPCD_WITH_INTERFACE)
        install(
            TARGETS epcd_interface
            EXPORT EPCDTargets
            ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
            LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
            RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    endif()

    write_basic_package_version_file(
        ${CMAKE_CURRENT_BINARY_DIR}/EPCDConfigVersion.cmake
        VERSION ${PROJECT_VERSION}
        COMPATIBILITY SameMajorVersion)
    configure_package_config_file(
        ${CMAKE_CURRENT_SOURCE_DIR}/cmake/EPCDConfig.cmake.in
        ${CMAKE_CURRENT_BINARY_DIR}/EPCDConfig.cmake
        INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/EPCD)
    install(
        FILES ${CMAKE_CURRENT_BINARY_DIR}/EPCDConfig.cmake
              ${CMAKE_CURRENT_BINARY_DIR}/EPCDConfigVersion.cmake
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/EPCD)
    install(
        EXPORT EPCDTargets
        NAMESPACE EPCD::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/EPCD)
endif()
