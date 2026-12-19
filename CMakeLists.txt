cmake_minimum_required(VERSION 3.16)

project(VisualSort VERSION 1.1.0 LANGUAGES C CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(VISUALSORT_BUILD_TESTS "Build the self tests" ON)
option(VISUALSORT_ENABLE_TRACE "Build frame timing and custom generator data trace support" OFF)

# Compiler / linker settings live in dedicated modules and are applied through
# target_* interfaces (no global flags or macros).
include(cmake/QuickJS.cmake)
include(cmake/CompilerOptions.cmake)

# QuickJS is integrated by its own CMake module.
visualsort_add_quickjs()

enable_language(RC)
add_subdirectory(src)

if(VISUALSORT_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
