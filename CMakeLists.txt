cmake_minimum_required(VERSION 3.16)

project(VisualSort VERSION 1.1.0 LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(VISUALSORT_BUILD_TESTS "Build the self tests" ON)
option(VISUALSORT_ENABLE_TRACE "Build frame timing and custom generator data trace support" OFF)
option(VISUALSORT_ENABLE_VULKAN "Use the optional Vulkan off-screen chart renderer (needs Vulkan headers)" ON)

# Build-time app limits exposed through the generated config.h.
set(VISUALSORT_MAX_ANIMATION_SPEED 2000 CACHE STRING
    "Maximum animation playback speed in steps per second (at least 2)")
set(VISUALSORT_MAX_DATA_SIZE 1000 CACHE STRING
    "Maximum number of data elements (8..65535)")

if(NOT VISUALSORT_MAX_ANIMATION_SPEED MATCHES "^[0-9]+$")
    message(FATAL_ERROR "VISUALSORT_MAX_ANIMATION_SPEED must be an integer")
endif()
if(VISUALSORT_MAX_ANIMATION_SPEED LESS 2)
    message(FATAL_ERROR "VISUALSORT_MAX_ANIMATION_SPEED must be at least 2")
endif()

if(NOT VISUALSORT_MAX_DATA_SIZE MATCHES "^[0-9]+$")
    message(FATAL_ERROR "VISUALSORT_MAX_DATA_SIZE must be an integer")
endif()
if(VISUALSORT_MAX_DATA_SIZE LESS 8 OR VISUALSORT_MAX_DATA_SIZE GREATER 65535)
    message(FATAL_ERROR "VISUALSORT_MAX_DATA_SIZE must be between 8 and 65535")
endif()

configure_file(
    "${PROJECT_SOURCE_DIR}/src/config.h.in"
    "${CMAKE_BINARY_DIR}/generated/config.h"
    @ONLY
)

# Compiler / linker settings live in dedicated modules and are applied through
# target_* interfaces (no global flags or macros).
include(cmake/QuickJS.cmake)
include(cmake/CompilerOptions.cmake)
include(cmake/Vulkan.cmake)

# QuickJS is integrated by its own CMake module.
visualsort_add_quickjs()

enable_language(RC)
add_subdirectory(src)

if(VISUALSORT_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
