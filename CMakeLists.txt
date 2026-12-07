cmake_minimum_required(VERSION 3.25)

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" VJP8_VERSION)
string(STRIP "${VJP8_VERSION}" VJP8_VERSION)

project(VJP8 VERSION ${VJP8_VERSION} LANGUAGES C CXX)

option(VJP8_BUILD_PLUGIN "Build the JUCE plugin and standalone app" OFF)
option(VJP8_BUILD_WEB "Build the web page (core to WASM with web/build.sh, then the UI bundle)" OFF)
option(VJP8_BUILD_TESTS "Build the Catch2 test suites" ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if(APPLE)
  set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "Minimum macOS version")
endif()

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# Determinism (SPEC §9.4): no FMA contraction, no fast-math, anywhere in the core.
add_library(vjp8_flags INTERFACE)
if(MSVC)
  target_compile_options(vjp8_flags INTERFACE /fp:precise /utf-8)
else()
  target_compile_options(vjp8_flags INTERFACE -ffp-contract=off -fno-fast-math)
endif()
# WASM SIMD (0.1.2): the core and its tests use the SIMD128 back end of core/jp/simd2.h, as
# web/build.sh and the WASM benchmark already do.
if(EMSCRIPTEN)
  target_compile_options(vjp8_flags INTERFACE -msimd128)
endif()
# GCC 13 (Ubuntu 24.04, CI's Linux compiler) miscompiles a switch inside a loop at -O3 through its
# loop unswitching: AC-P4.1 fails there and passes with GCC 16, Clang and -fno-unswitch-loops (D-069).
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 13
   AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 14)
  target_compile_options(vjp8_flags INTERFACE -fno-unswitch-loops)
endif()

add_subdirectory(core)

if(VJP8_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

if(VJP8_BUILD_PLUGIN AND NOT EMSCRIPTEN)
  add_subdirectory(third_party/JUCE EXCLUDE_FROM_ALL)
  add_subdirectory(plugin)
endif()

if(VJP8_BUILD_WEB AND NOT EMSCRIPTEN)
  find_program(NPM_EXECUTABLE npm REQUIRED)
  add_custom_target(vjp8_web ALL
    COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/web/build.sh"
    COMMAND "${NPM_EXECUTABLE}" --prefix "${CMAKE_CURRENT_SOURCE_DIR}/ui" run build
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    COMMENT "Building the web page (WASM core and UI bundle)"
    VERBATIM)
endif()

# The §9.1 benchmark and the §15.4 capture tool (native only).
if(NOT EMSCRIPTEN)
  add_subdirectory(tools/bench)
  add_subdirectory(tools/capture)
endif()
