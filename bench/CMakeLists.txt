find_package(benchmark CONFIG REQUIRED)
find_package(Boost CONFIG REQUIRED)
find_package(GTest CONFIG REQUIRED)

add_library(epcd_bench_common INTERFACE)
target_include_directories(epcd_bench_common INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(epcd_bench_common INTERFACE EPCD::Core)
if(TARGET Boost::headers)
    target_link_libraries(epcd_bench_common INTERFACE Boost::headers)
else()
    target_include_directories(epcd_bench_common INTERFACE ${Boost_INCLUDE_DIRS})
endif()
if(NOT MSVC)
    # Keep recursive depth from being turned into a tail call or folded away.
    target_compile_options(epcd_bench_common INTERFACE -fno-optimize-sibling-calls -fno-omit-frame-pointer)
endif()

function(epcd_add_bench name)
    add_executable(${name} ${CMAKE_CURRENT_SOURCE_DIR}/${name}.cpp)
    target_link_libraries(${name} PRIVATE epcd_bench_common ${ARGN})
    set_target_properties(${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
    target_compile_features(${name} PRIVATE cxx_std_17)
endfunction()

epcd_add_bench(bench_models benchmark::benchmark_main)
epcd_add_bench(bench_mixed benchmark::benchmark_main)
epcd_add_bench(bench_tail)
epcd_add_bench(bench_regime)
epcd_add_bench(bench_smoke GTest::gtest_main)

# Keep assertions active in the smoke tests even in Release builds. The death
# tests in bench_smoke verify that invalid Result access is diagnosed instead of
# returning a silent garbage value. Other benchmark targets stay NDEBUG.
if(MSVC)
    target_compile_options(bench_smoke PRIVATE /UNDEBUG)
else()
    target_compile_options(bench_smoke PRIVATE -UNDEBUG)
endif()

# Portable fault injection. This is the Windows-friendly counterpart to
# bench_fiu: it has no external dependency and keeps the same epcd/leaf point.
add_executable(bench_fault ${CMAKE_CURRENT_SOURCE_DIR}/bench_fault.cpp)
target_link_libraries(bench_fault PRIVATE epcd_bench_common benchmark::benchmark)
target_compile_definitions(bench_fault PRIVATE EPCD_BENCH_WITH_PORTABLE_FAULT=1)
target_compile_features(bench_fault PRIVATE cxx_std_17)
set_target_properties(bench_fault PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

find_package(PkgConfig QUIET)
if(PkgConfig_FOUND)
    pkg_check_modules(LIBFIU QUIET libfiu)
endif()
if(LIBFIU_FOUND)
    add_executable(bench_fiu ${CMAKE_CURRENT_SOURCE_DIR}/bench_fiu.cpp)
    target_link_libraries(bench_fiu PRIVATE epcd_bench_common benchmark::benchmark ${LIBFIU_LIBRARIES})
    target_include_directories(bench_fiu PRIVATE ${LIBFIU_INCLUDE_DIRS})
    if(LIBFIU_LIBRARY_DIRS)
        target_link_directories(bench_fiu PRIVATE ${LIBFIU_LIBRARY_DIRS})
    endif()
    target_compile_definitions(bench_fiu PRIVATE EPCD_BENCH_WITH_FIU=1 FIU_ENABLE=1)
    target_compile_features(bench_fiu PRIVATE cxx_std_17)
    set_target_properties(bench_fiu PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
else()
    message(STATUS "libfiu not found; bench_fiu is disabled")
endif()

if(EPCD_BUILD_TESTS)
    add_test(NAME epcd_bench_smoke COMMAND bench_smoke)
endif()
