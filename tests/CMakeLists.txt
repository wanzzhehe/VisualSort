# One test executable, one entry point (tests/support/test_runner.cpp).
# Test sources stay split by module; each module directory contributes its
# files to the same target through target_sources().
add_executable(visualsort_tests
    support/test_runner.cpp
)
target_include_directories(visualsort_tests PRIVATE "${PROJECT_SOURCE_DIR}/tests")
target_link_libraries(visualsort_tests PRIVATE
    visualsort_app
    visualsort_sorting
    visualsort_data
    visualsort_javascript
)
visualsort_configure_target(visualsort_tests)

add_subdirectory(sorting)
add_subdirectory(data)
add_subdirectory(scripting)
add_subdirectory(ui)

add_test(NAME visualsort.tests COMMAND visualsort_tests)
