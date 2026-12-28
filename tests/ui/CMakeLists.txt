target_sources(visualsort_tests PRIVATE
    test_ui_numeric.cpp
    test_field_editor.cpp
    test_button_widget.cpp
    test_dropdown_widget.cpp
    test_code_editor.cpp
    test_chart_scene.cpp
)
target_link_libraries(visualsort_tests PRIVATE visualsort_ui)
