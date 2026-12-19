add_library(visualsort_data STATIC
    data_generator.cpp
)
target_include_directories(visualsort_data PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(visualsort_data PUBLIC visualsort_sorting)
visualsort_configure_target(visualsort_data)
