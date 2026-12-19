add_library(visualsort_audio STATIC
    audio_engine.cpp
)
target_include_directories(visualsort_audio PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(visualsort_audio PUBLIC winmm)
visualsort_configure_target(visualsort_audio)
