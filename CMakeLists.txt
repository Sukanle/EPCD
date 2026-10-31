cmake_minimum_required(VERSION 3.20)
project(EPCD VERSION 0.1.0 LANGUAGES CXX)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(EPCD_IS_TOP_LEVEL ON)
else()
    set(EPCD_IS_TOP_LEVEL OFF)
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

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
option(EPCD_INSTALL "Generate EPCD install rules" ${EPCD_IS_TOP_LEVEL})
option(EPCD_BUILD_INTERFACE "Build the ABIX Interface adapter target" ON)
set(EPCD_ABIX_REPOSITORY
    "git@github.com:sukanle/ABIX.git"
    CACHE STRING "ABIX Git repository fetched when find_package(ABIX) fails")
set(EPCD_ABIX_TAG "v0.2.3" CACHE STRING "ABIX Git tag or commit to fetch")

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

set(EPCD_WITH_INTERFACE OFF)
if(EPCD_BUILD_INTERFACE)
    # Prefer an installed ABIX package. When it is absent, FetchContent clones
    # the ABIX repository over SSH and builds only its header-only runtime.
    if(NOT TARGET ABIX::runtime)
        find_package(ABIX CONFIG QUIET COMPONENTS runtime)
    endif()

    if(NOT TARGET ABIX::runtime)
        include(FetchContent)
        message(STATUS "ABIX package not found; fetching ${EPCD_ABIX_REPOSITORY} (${EPCD_ABIX_TAG})")
        set(ABIX_BUILD_RUNTIME_ONLY
            ON
            CACHE BOOL "Build only the header-only ABIX runtime" FORCE)
        set(ABIX_INSTALL OFF CACHE BOOL "Do not generate ABIX install rules" FORCE)
        FetchContent_Declare(
            abix
            GIT_REPOSITORY "${EPCD_ABIX_REPOSITORY}"
            GIT_TAG "${EPCD_ABIX_TAG}"
            GIT_SHALLOW TRUE
            GIT_PROGRESS TRUE
            GIT_SUBMODULES_RECURSE TRUE)
        FetchContent_MakeAvailable(abix)
    endif()

    if(NOT TARGET ABIX::runtime)
        message(FATAL_ERROR
            "ABIX::runtime was not provided. Install ABIX with its CMake package, "
            "check SSH access to GitHub, or override EPCD_ABIX_REPOSITORY.")
    endif()

    # ABIX is header-only at runtime. Collect the build-tree include roots from
    # ABIX::runtime and MICS::MICS; EPCDConfig adds the installed ABIX package.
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

    add_library(epcd_interface STATIC
        src/SKL/EPCD/Interface/CategoryRegistry.cpp
        src/SKL/EPCD/Interface/ErrorCategory.cpp)
    add_library(EPCD::Interface ALIAS epcd_interface)
    set_target_properties(epcd_interface PROPERTIES
        EXPORT_NAME Interface
        POSITION_INDEPENDENT_CODE ON)
    target_compile_features(epcd_interface PUBLIC cxx_std_17)
    target_link_libraries(epcd_interface PUBLIC epcd_core)
    foreach(_abix_include IN LISTS _epcd_abix_includes)
        target_include_directories(epcd_interface PUBLIC $<BUILD_INTERFACE:${_abix_include}>)
    endforeach()

    set(EPCD_WITH_INTERFACE ON)
endif()

if(EPCD_BUILD_TESTS)
    enable_testing()
    add_subdirectory(test)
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
