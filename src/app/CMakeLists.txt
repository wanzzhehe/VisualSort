add_library(visualsort_app STATIC
    app.cpp
    app_actions.cpp
    app_commands.cpp
    app_helpers.cpp
    app_input.cpp
    app_layout.cpp
    app_playback.cpp
    app_render.cpp
    field_editor.cpp
    volume_control.cpp
)
target_include_directories(visualsort_app PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(visualsort_app PUBLIC
    visualsort_ui
    visualsort_audio
    visualsort_sorting
    visualsort_data
    visualsort_javascript
    visualsort_common
)
# Native file dialogs and shell association queries for external .js editing.
target_link_libraries(visualsort_app PRIVATE comdlg32 shlwapi)
if(VISUALSORT_ENABLE_TRACE)
    target_sources(visualsort_app PRIVATE frame_trace.cpp)
    target_compile_definitions(visualsort_app PUBLIC VISUALSORT_ENABLE_TRACE=1)
endif()
visualsort_configure_target(visualsort_app)
