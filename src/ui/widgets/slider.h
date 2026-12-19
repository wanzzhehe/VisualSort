#pragma once

#include "ui/core/ui_component.h"

namespace vs::ui {

// Horizontal slider track + thumb. Bounds represent the visible 6px track.
class SliderWidget : public UiComponent {
public:
    using UiComponent::Render;
    static constexpr float kInset = 8.0f;

    void Render(const UiRenderContext& ctx, float t, bool active) const;
    float HandlePosition(float t) const;
};

}  // namespace vs::ui
