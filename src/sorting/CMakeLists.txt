add_library(visualsort_sorting STATIC
    sort_engine.cpp
    algo_info.cpp
)
target_include_directories(visualsort_sorting PUBLIC "${PROJECT_SOURCE_DIR}/src")
visualsort_configure_target(visualsort_sorting)
