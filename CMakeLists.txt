cmake_minimum_required(VERSION 3.25)

project(VTX3 VERSION 0.1.0 LANGUAGES C CXX)

option(VTX3_BUILD_PLUGIN "Build the JUCE plugin (VST3/AU) and the standalone app" OFF)
option(VTX3_BUILD_WEB "Build the web AudioWorklet module (Emscripten only)" OFF)
option(VTX3_BUILD_TESTS "Build the Catch2 test binary vtx3_tests" ON)
option(VTX3_BUILD_BENCH "Build the render benchmark vtx3_bench (tools/bench, §9.1)" ${VTX3_BUILD_TESTS})

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

get_property(VTX3_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT VTX3_MULTI_CONFIG AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(Vtx3Determinism)
include(Vtx3Embed)

# AudioPluginsCore (cmake/Versions.cmake) pins and fetches JUCE, Catch2 and pluginval and brings the shared
# build settings, the pluginval tests and the offline-render and aliasing harness. The core-only and WASM test
# builds take just its Catch2 pin (tests/CMakeLists.txt), the web build needs nothing from it.
if(VTX3_BUILD_PLUGIN OR VTX3_BUILD_TESTS)
  include(cmake/Versions.cmake)
  include(cmake/FetchCore.cmake)
endif()
if(VTX3_BUILD_PLUGIN)
  if(EMSCRIPTEN)
    message(FATAL_ERROR "VTX3_BUILD_PLUGIN cannot be used with Emscripten")
  endif()
  set(TEMPLATE_BUILD_TESTS ${VTX3_BUILD_TESTS})
  set(CATCH_INSTALL_DOCS OFF CACHE BOOL "" FORCE)
  set(CATCH_INSTALL_EXTRAS OFF CACHE BOOL "" FORCE)
  include("${TEMPLATE_CORE_DIR}/cmake/TemplateCore.cmake")
  set(CMAKE_CXX_STANDARD 17)  # SPEC §9.4: VTX-3's own code is C++17; the core's harness asks for 20 itself
endif()

add_subdirectory(core)

if(VTX3_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

if(VTX3_BUILD_BENCH)
  add_subdirectory(tools/bench)
endif()

if(VTX3_BUILD_PLUGIN)
  add_subdirectory(plugin)
endif()

if(VTX3_BUILD_WEB)
  if(NOT EMSCRIPTEN)
    message(FATAL_ERROR "VTX3_BUILD_WEB needs the Emscripten toolchain (emcmake cmake ...)")
  endif()
  if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/web/CMakeLists.txt")
    add_subdirectory(web)
  else()
    message(STATUS "VTX-3: web/ not present yet")
  endif()
endif()
