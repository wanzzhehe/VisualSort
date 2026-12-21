target_sources(visualsort_tests PRIVATE
    test_ui_numeric.cpp
    test_button_widget.cpp
)
target_link_libraries(visualsort_tests PRIVATE visualsort_ui)
