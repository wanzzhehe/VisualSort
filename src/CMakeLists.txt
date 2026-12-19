add_subdirectory(common)
add_subdirectory(sorting)
add_subdirectory(data)
add_subdirectory(javascript)
add_subdirectory(ui)
add_subdirectory(audio)
add_subdirectory(app)

configure_file(
    "${PROJECT_SOURCE_DIR}/resources/app.rc.in"
    "${CMAKE_CURRENT_BINARY_DIR}/visualsort_app.rc"
    @ONLY
)

add_executable(VisualSort WIN32
    main.cpp
    "${CMAKE_CURRENT_BINARY_DIR}/visualsort_app.rc"
)
visualsort_configure_target(VisualSort)
target_include_directories(VisualSort PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(VisualSort PRIVATE visualsort_app shell32)
set_target_properties(VisualSort PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

if(NOT MSVC)
    # Fully static MinGW runtime, including libwinpthread: a dynamically linked
    # libwinpthread-1.dll can be missing or too old on other machines (missing
    # clock_gettime64), so keep VisualSort.exe a standalone executable.
    target_link_options(VisualSort PRIVATE -mwindows -static -static-libgcc -static-libstdc++)
endif()
