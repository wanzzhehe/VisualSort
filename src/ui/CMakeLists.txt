# Custom GDI+ UI layer.
#   core/     base component hierarchy, context, layout/model, theme, helpers
#   widgets/  reusable widgets (buttons, dropdown, slider, numeric field, cards)
#   panels/   functional panels (background, header, stats, chart, playback, data, script)
#   overlays/ debug output popup, tooltip and volume popup overlays
#   editor/   custom code editor (also a UiComponent)
add_library(visualsort_ui STATIC
    core/gdi_utils.cpp
    core/panel.cpp
    editor/code_editor.cpp
    widgets/icon.cpp
    widgets/button.cpp
    widgets/chip.cpp
    widgets/dropdown.cpp
    widgets/window_button.cpp
    widgets/slider.cpp
    widgets/num_field.cpp
    widgets/stat_card.cpp
    panels/background_panel.cpp
    panels/header_panel.cpp
    panels/stats_panel.cpp
    panels/chart_panel.cpp
    panels/chart_scene.cpp
    panels/playback_panel.cpp
    panels/data_panel.cpp
    panels/script_panel.cpp
    overlays/debug_popup.cpp
    overlays/tooltip.cpp
    overlays/volume_popup.cpp
    vulkan/chart_renderer.cpp
)
target_include_directories(visualsort_ui PUBLIC "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(visualsort_ui PUBLIC
    gdiplus
    visualsort_common
)
# GetAlgoInfo() is referenced by ScriptPanel's built-in algorithm profile.
# msimg32 provides AlphaBlend for cached card backgrounds and the Vulkan
# chart renderer's off-screen composite.
target_link_libraries(visualsort_ui PRIVATE visualsort_sorting msimg32)
visualsort_configure_target(visualsort_ui)
visualsort_enable_vulkan(visualsort_ui)
