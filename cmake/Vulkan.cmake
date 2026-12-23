#[[
Optional Vulkan support for the chart panel's off-screen renderer.

The renderer loads vulkan-1.dll dynamically at runtime (VK_NO_PROTOTYPES), so
only the Vulkan headers are required at build time. When they cannot be found
the UI library is built without VISUALSORT_HAS_VULKAN and ChartPanel uses its
GDI+ fallback renderer.
]]
function(visualsort_enable_vulkan target)
    if(NOT VISUALSORT_ENABLE_VULKAN)
        message(STATUS "VisualSort: Vulkan chart renderer disabled by option")
        return()
    endif()

    set(_vulkan_include_hints "")
    if(DEFINED ENV{VULKAN_SDK})
        list(APPEND _vulkan_include_hints "$ENV{VULKAN_SDK}/Include" "$ENV{VULKAN_SDK}/include")
        target_include_directories(${target} PRIVATE "$ENV{VULKAN_SDK}/Include")
    endif()

    include(CheckIncludeFileCXX)
    set(CMAKE_REQUIRED_INCLUDES ${_vulkan_include_hints})
    check_include_file_cxx(vulkan/vulkan.h VISUALSORT_HAVE_VULKAN_HEADER)
    unset(CMAKE_REQUIRED_INCLUDES)

    if(VISUALSORT_HAVE_VULKAN_HEADER)
        target_compile_definitions(${target} PRIVATE VISUALSORT_HAS_VULKAN=1)
        message(STATUS "VisualSort: Vulkan headers found; chart panel uses the Vulkan off-screen renderer")
    else()
        message(STATUS "VisualSort: Vulkan headers not found; chart panel falls back to GDI+")
    endif()
endfunction()
