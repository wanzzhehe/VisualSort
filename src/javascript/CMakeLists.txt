add_library(visualsort_javascript STATIC
    js_debug.cpp
    js_presets.cpp
    js_sort.cpp
    js_generator.cpp
)
target_include_directories(visualsort_javascript PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(visualsort_javascript PUBLIC
    quickjs
    visualsort_sorting
    visualsort_common
)
visualsort_configure_target(visualsort_javascript)
