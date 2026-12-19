add_library(visualsort_common STATIC
    text_util.cpp
    text_file.cpp
)
target_include_directories(visualsort_common PUBLIC "${PROJECT_SOURCE_DIR}/src")
visualsort_configure_target(visualsort_common)
