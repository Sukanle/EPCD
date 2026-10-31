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
set(EPCD_ABIX_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/ABIX"
    CACHE PATH "ABIX source tree used for the runtime interface")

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
    # Use ABIX's own CMake project through the third_party submodule. Runtime-only
    # configuration imports the header-only ABIX::runtime interface (plus MICS),
    # not AMC, DLL variants, tests, benchmarks or the aggregate ABIX::ABIX target.
    if(NOT TARGET ABIX::runtime)
        if(NOT EXISTS "${EPCD_ABIX_DIR}/CMakeLists.txt")
            message(FATAL_ERROR
                "ABIX submodule is missing at '${EPCD_ABIX_DIR}'. "
                "Run: git submodule update --init --recursive")
        endif()
        if(NOT EXISTS "${EPCD_ABIX_DIR}/MICS/CMakeLists.txt")
            message(FATAL_ERROR
                "ABIX MICS submodule is missing at '${EPCD_ABIX_DIR}/MICS'. "
                "Run: git submodule update --init --recursive")
        endif()
        set(ABIX_BUILD_RUNTIME_ONLY
            ON
            CACHE BOOL "Build only the header-only ABIX runtime" FORCE)
        set(ABIX_INSTALL OFF CACHE BOOL "Do not generate ABIX install rules" FORCE)
        add_subdirectory(
            "${EPCD_ABIX_DIR}"
            "${CMAKE_CURRENT_BINARY_DIR}/third_party/ABIX"
            EXCLUDE_FROM_ALL)
    endif()

    if(NOT TARGET ABIX::runtime)
        message(FATAL_ERROR "ABIX::runtime interface target was not provided by ${EPCD_ABIX_DIR}")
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
    # ABIX is header-only at runtime. The build tree gets its include roots here;
    # EPCDConfig adds the installed ABIX::runtime target to the exported package.
    target_include_directories(
        epcd_interface
        PUBLIC $<BUILD_INTERFACE:${EPCD_ABIX_DIR}/include>
               $<BUILD_INTERFACE:${EPCD_ABIX_DIR}/MICS/include>
               $<BUILD_INTERFACE:${EPCD_ABIX_DIR}/MICS/HLMD>)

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
